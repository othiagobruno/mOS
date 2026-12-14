/*
 * mOS libSystem — catálogos XML e SGML da libxml2 2.9.13 do macOS (catalog.h); a 2.13 do mOS foi compilada
 * --without-catalog. O modelo é o do catalog.c: o catálogo padrão é uma lista de referências a arquivos
 * (XML_CATALOG_FILES ou file:///etc/xml/catalog, que o macOS não tem: o padrão fica vazio), carregadas na primeira
 * consulta; os arquivos XML (OASIS, urn:oasis:names:tc:entity:xmlns:xml:catalog) viram entradas public, system,
 * rewriteSystem, delegatePublic/System, uri, rewriteURI, delegateURI e nextCatalog; os SGML (PUBLIC, SYSTEM,
 * DELEGATE, CATALOG, BASE...) ficam numa tabela por nome. A resolução segue a ordem do catalog.c (system,
 * rewrite pelo prefixo mais longo, delegate, depois public e nextCatalog). O parse do arquivo XML é o da dylib.
 */
#include "xml_onda13.h"

enum { T_NONE, T_CATALOG, T_BROKEN, T_NEXT, T_GROUP, T_PUBLIC, T_SYSTEM, T_REWRITE_SYSTEM, T_DELEGATE_PUBLIC,
       T_DELEGATE_SYSTEM, T_URI, T_REWRITE_URI, T_DELEGATE_URI, T_REMOVED,
       S_ENTITY = 100, S_PENTITY, S_DOCTYPE, S_LINKTYPE, S_NOTATION, S_PUBLIC, S_SYSTEM, S_DELEGATE, S_BASE,
       S_CATALOG, S_DOCUMENT, S_SGMLDECL };
enum { PREFER_NONE, PREFER_PUBLIC, PREFER_SYSTEM };
enum { CAT_XML = 1, CAT_SGML = 2 };
#define MAX_PROF 50
#define QUEBRA ((xmlChar *)(intptr_t)-1)      /* XML_CATAL_BREAK: delegação sem resultado, parar */

typedef struct ent {
    int type;
    xmlChar *name, *value, *URL;
    int prefer;
    struct ent *children, *next, *group;
    int profundidade;
} ent;

typedef struct _xmlCatalog {
    int type;
    int prefer;
    ent *xml;      /* XML: entradas de topo (T_CATALOG) */
    ent *sgml;     /* SGML: lista por nome */
} xmlCatalog, *xmlCatalogPtr;

static int g_debug, g_init, g_prefer = PREFER_PUBLIC, g_allow = 3 /* XML_CATA_ALLOW_ALL */;
static xmlCatalogPtr g_padrao;

static void dbg(const char *fmt, const char *a, const char *b) {
    if (g_debug) xml13_erro(fmt, a ? a : "", b ? b : "");
}

static ent *novo(int type, const xmlChar *name, const xmlChar *value, const xmlChar *url, int prefer, ent *group) {
    ent *e = calloc(1, sizeof *e);
    if (!e) return 0;
    e->type = type;
    e->name = name ? xml13_strdup((const char *)name) : 0;
    e->value = value ? xml13_strdup((const char *)value) : 0;
    e->URL = url ? xml13_strdup((const char *)url) : value ? xml13_strdup((const char *)value) : 0;
    e->prefer = prefer;
    e->group = group;
    return e;
}
static void livre_lista(ent *e);
static void livre(ent *e) {
    if (!e) return;
    xml13_free(e->name); xml13_free(e->value); xml13_free(e->URL);
    switch (e->type) {
    case T_CATALOG: case T_BROKEN: case T_NEXT: case T_DELEGATE_PUBLIC: case T_DELEGATE_SYSTEM: case T_DELEGATE_URI:
        livre_lista(e->children);
    }
    free(e);
}
static void livre_lista(ent *e) { while (e) { ent *n = e->next; livre(e); e = n; } }

static xmlCatalogPtr cat_novo(int type, int prefer) {
    xmlCatalogPtr c = calloc(1, sizeof *c);
    if (c) { c->type = type; c->prefer = prefer; }
    return c;
}

/* ---------------------------------------------------------------- utilidades */
static xmlChar *uri_base(const xmlChar *uri, const xmlChar *base) {
    xmlChar *(*b)(const xmlChar *, const xmlChar *) = XF(xmlChar *(*)(const xmlChar *, const xmlChar *), xmlBuildURI);
    if (b && uri) { xmlChar *r = b(uri, base); if (r) return r; }
    return uri ? xml13_strdup((const char *)uri) : 0;
}
static int igual(const xmlChar *a, const xmlChar *b) { return a && b ? !strcmp((const char *)a, (const char *)b) : a == b; }
static int prefixo(const xmlChar *s, const xmlChar *p) { return s && p && !strncmp((const char *)s, (const char *)p, strlen((const char *)p)); }
static int branco(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

/* PUBLIC: brancos colapsados num espaço, sem as pontas */
static xmlChar *normaliza_pub(const xmlChar *pub) {
    if (!pub) return 0;
    size_t n = strlen((const char *)pub);
    xmlChar *r = xml13_malloc(n + 1), *o = r;
    if (!r) return 0;
    int esp = 0;
    const xmlChar *p = pub;
    while (branco(*p)) p++;
    for (; *p; p++) {
        if (branco(*p)) { esp = 1; continue; }
        if (esp && o != r) *o++ = ' ';
        esp = 0;
        *o++ = *p;
    }
    *o = 0;
    return r;
}
/* urn:publicid: (RFC 3151) volta a ser um PUBLIC */
static xmlChar *urn_pub(const xmlChar *urn) {
    if (!prefixo(urn, (const xmlChar *)"urn:publicid:")) return 0;
    const xmlChar *p = urn + 13;
    xmlChar *r = xml13_malloc(strlen((const char *)p) * 2 + 1), *o = r;
    if (!r) return 0;
    while (*p) {
        if (*p == '+') *o++ = ' ';
        else if (*p == ':') { *o++ = '/'; *o++ = '/'; }
        else if (*p == ';') { *o++ = ':'; *o++ = ':'; }
        else if (*p == '%' && p[1] == '2' && p[2] == 'B') { *o++ = '+'; p += 2; }
        else if (*p == '%' && p[1] == '3' && p[2] == 'A') { *o++ = ':'; p += 2; }
        else if (*p == '%' && p[1] == '2' && p[2] == 'F') { *o++ = '/'; p += 2; }
        else if (*p == '%' && p[1] == '3' && p[2] == 'B') { *o++ = ';'; p += 2; }
        else if (*p == '%' && p[1] == '2' && p[2] == '7') { *o++ = '\''; p += 2; }
        else if (*p == '%' && p[1] == '3' && p[2] == 'F') { *o++ = '?'; p += 2; }
        else if (*p == '%' && p[1] == '2' && p[2] == '3') { *o++ = '#'; p += 2; }
        else if (*p == '%' && p[1] == '2' && p[2] == '5') { *o++ = '%'; p += 2; }
        else *o++ = *p;
        p++;
    }
    *o = 0;
    return r;
}

/* ---------------------------------------------------------------- arquivos XML */
static const char NS_CAT[] = "urn:oasis:names:tc:entity:xmlns:xml:catalog";

static xmlChar *prop(xmlNodePtr n, const char *nome) {
    xmlChar *(*gp)(const xmlNode *, const xmlChar *) = XF(xmlChar *(*)(const xmlNode *, const xmlChar *), xmlGetProp);
    return gp ? gp(n, (const xmlChar *)nome) : 0;
}
static void anexa(ent **lista, ent *e) {
    if (!e) return;
    if (!*lista) { *lista = e; return; }
    ent *c = *lista;
    while (c->next) c = c->next;
    c->next = e;
}

static void le_nos(xmlNodePtr n, int prefer, ent *pai, ent *grupo, const xmlChar *base);
static void le_no(xmlNodePtr n, int prefer, ent *pai, ent *grupo, const xmlChar *base) {
    static const struct { const char *el, *a_nome, *a_val; int tipo; } tab[] = {
        {"public", "publicId", "uri", T_PUBLIC}, {"system", "systemId", "uri", T_SYSTEM},
        {"rewriteSystem", "systemIdStartString", "rewritePrefix", T_REWRITE_SYSTEM},
        {"delegatePublic", "publicIdStartString", "catalog", T_DELEGATE_PUBLIC},
        {"delegateSystem", "systemIdStartString", "catalog", T_DELEGATE_SYSTEM},
        {"uri", "name", "uri", T_URI}, {"rewriteURI", "uriStartString", "rewritePrefix", T_REWRITE_URI},
        {"delegateURI", "uriStartString", "catalog", T_DELEGATE_URI}, {"nextCatalog", 0, "catalog", T_NEXT},
    };
    xmlChar *xb = 0;
    xmlChar *(*gnp)(const xmlNode *, const xmlChar *, const xmlChar *) =
        XF(xmlChar *(*)(const xmlNode *, const xmlChar *, const xmlChar *), xmlGetNsProp);
    if (gnp) xb = gnp(n, (const xmlChar *)"base", XML_XML_NAMESPACE);
    xmlChar *nbase = xb ? uri_base(xb, base) : 0;
    const xmlChar *b = nbase ? nbase : base;
    if (!strcmp((const char *)n->name, "group")) {
        xmlChar *pr = prop(n, "prefer");
        int p2 = prefer;
        if (pr) {
            if (!strcmp((const char *)pr, "system")) p2 = PREFER_SYSTEM;
            else if (!strcmp((const char *)pr, "public")) p2 = PREFER_PUBLIC;
            else xml13_erro("Invalid value for prefer: '%s'\n", pr);
            xml13_free(pr);
        }
        ent *g = novo(T_GROUP, 0, 0, b, p2, grupo);
        anexa(&pai->children, g);
        le_nos(n->children, p2, pai, g, b);
    } else {
        for (unsigned i = 0; i < sizeof tab / sizeof tab[0]; i++) {
            if (strcmp((const char *)n->name, tab[i].el)) continue;
            xmlChar *nm = tab[i].a_nome ? prop(n, tab[i].a_nome) : 0;
            xmlChar *v = prop(n, tab[i].a_val);
            if ((tab[i].a_nome && !nm) || !v) {
                xml13_erro("%s entry lacks '%s'\n", tab[i].el, !v ? tab[i].a_val : tab[i].a_nome);
            } else {
                xmlChar *url = uri_base(v, b);
                xmlChar *nn = tab[i].tipo == T_PUBLIC || tab[i].tipo == T_DELEGATE_PUBLIC ? normaliza_pub(nm) : 0;
                ent *e = novo(tab[i].tipo, nn ? nn : nm, v, url, prefer, grupo);
                xml13_free(nn);
                xml13_free(url);
                anexa(&pai->children, e);
            }
            xml13_free(nm);
            xml13_free(v);
            break;
        }
    }
    xml13_free(xb);
    xml13_free(nbase);
}
static void le_nos(xmlNodePtr n, int prefer, ent *pai, ent *grupo, const xmlChar *base) {
    for (; n; n = n->next)
        if (n->type == XML_ELEMENT_NODE && n->ns && igual(n->ns->href, (const xmlChar *)NS_CAT) && n->name)
            le_no(n, prefer, pai, grupo, base);
}

xmlDocPtr xmlParseCatalogFile(const char *filename) {
    if (!filename) return 0;
    xmlDocPtr (*rf)(const char *, const char *, int) = XF(xmlDocPtr (*)(const char *, const char *, int), xmlReadFile);
    return rf ? rf(filename, 0, 0) : 0;
}

/* carrega o arquivo de catálogo XML: uma entrada T_CATALOG cujos filhos são as entradas do arquivo */
static ent *le_arquivo_xml(int prefer, const xmlChar *arquivo) {
    if (!arquivo) return 0;
    xmlDocPtr doc = xmlParseCatalogFile((const char *)arquivo);
    if (!doc) { dbg("Failed to parse catalog %s\n", (const char *)arquivo, 0); return 0; }
    void (*fd)(xmlDocPtr) = XF(void (*)(xmlDocPtr), xmlFreeDoc);
    xmlNodePtr raiz = doc->children;
    while (raiz && raiz->type != XML_ELEMENT_NODE) raiz = raiz->next;
    ent *pai = 0;
    if (raiz && raiz->name && !strcmp((const char *)raiz->name, "catalog") && raiz->ns &&
        igual(raiz->ns->href, (const xmlChar *)NS_CAT)) {
        pai = novo(T_CATALOG, 0, 0, arquivo, prefer, 0);
        xmlChar *pr = prop(raiz, "prefer");
        int p2 = prefer;
        if (pr) {
            if (!strcmp((const char *)pr, "system")) p2 = PREFER_SYSTEM;
            else if (!strcmp((const char *)pr, "public")) p2 = PREFER_PUBLIC;
            xml13_free(pr);
        }
        if (pai) le_nos(raiz->children, p2, pai, 0, arquivo);
    } else xml13_erro("File %s is not an XML Catalog\n", (const char *)arquivo);
    if (fd) fd(doc);
    return pai;
}

/* xmlFetchXMLCatalogFile: carrega os filhos de uma referência (catalog, nextCatalog, delegate*) */
static int busca(ent *c) {
    if (!c) return -1;
    if (c->children) return 0;
    if (!c->URL) return -1;
    ent *d = le_arquivo_xml(c->prefer, c->URL);
    if (!d) { c->type = c->type == T_CATALOG ? T_BROKEN : c->type; return -1; }
    if (c->type == T_CATALOG) { c->children = d->children; d->children = 0; livre(d); }
    else c->children = d;
    return 0;
}

/* ---------------------------------------------------------------- resolução XML */
static xmlChar *lista_resolve(ent *c, const xmlChar *pub, const xmlChar *sys, int prof);
static xmlChar *lista_resolve_uri(ent *c, const xmlChar *uri, int prof);

static xmlChar *resolve_entradas(ent *c, const xmlChar *pub, const xmlChar *sys, int prof) {
    if (prof > MAX_PROF) { xml13_erro("Detected recursion in catalog %s\n", c && c->name ? (const char *)c->name : ""); return 0; }
    int temDel = 0, temProx = 0;
    if (sys) {
        ent *rw = 0; size_t lrw = 0;
        for (ent *e = c; e; e = e->next) {
            switch (e->type) {
            case T_SYSTEM:
                if (igual(sys, e->name)) { dbg("Found system match %s, using %s\n", (const char *)e->name, (const char *)e->URL); return xml13_strdup((const char *)e->URL); }
                break;
            case T_REWRITE_SYSTEM: {
                size_t l = e->name ? strlen((const char *)e->name) : 0;
                if (l > lrw && prefixo(sys, e->name)) { lrw = l; rw = e; }
                break;
            }
            case T_DELEGATE_SYSTEM: if (prefixo(sys, e->name)) temDel++; break;
            case T_NEXT: temProx++; break;
            }
        }
        if (rw) {
            xml13_buf b = {0};
            xml13_buf_str(&b, (const char *)rw->URL);
            xml13_buf_str(&b, (const char *)sys + lrw);
            xmlChar *r = xml13_strdup(b.p ? b.p : "");
            free(b.p);
            dbg("Using rewriting rule %s -> %s\n", (const char *)rw->name, (const char *)r);
            return r;
        }
        if (temDel) {
            const xmlChar *vistos[MAX_PROF]; int nv = 0;
            for (ent *e = c; e; e = e->next) {
                if (e->type != T_DELEGATE_SYSTEM || !prefixo(sys, e->name)) continue;
                int dup = 0;
                for (int i = 0; i < nv; i++) if (igual(vistos[i], e->URL)) dup = 1;
                if (dup || nv >= MAX_PROF) continue;
                vistos[nv++] = e->URL;
                busca(e);
                if (e->children) {
                    xmlChar *r = lista_resolve(e->children, 0, sys, prof + 1);
                    if (r && r != QUEBRA) return r;
                }
            }
            return QUEBRA;
        }
    }
    if (pub) {
        for (ent *e = c; e; e = e->next) {
            switch (e->type) {
            case T_PUBLIC:
                if (igual(pub, e->name)) { dbg("Found public match %s\n", (const char *)e->name, 0); return xml13_strdup((const char *)e->URL); }
                break;
            case T_DELEGATE_PUBLIC:
                if (prefixo(pub, e->name) && e->prefer == PREFER_PUBLIC) temDel++;
                break;
            case T_NEXT: if (!sys) temProx++; break;
            }
        }
        if (temDel) {
            const xmlChar *vistos[MAX_PROF]; int nv = 0;
            for (ent *e = c; e; e = e->next) {
                if (e->type != T_DELEGATE_PUBLIC || e->prefer != PREFER_PUBLIC || !prefixo(pub, e->name)) continue;
                int dup = 0;
                for (int i = 0; i < nv; i++) if (igual(vistos[i], e->URL)) dup = 1;
                if (dup || nv >= MAX_PROF) continue;
                vistos[nv++] = e->URL;
                busca(e);
                if (e->children) {
                    xmlChar *r = lista_resolve(e->children, pub, 0, prof + 1);
                    if (r && r != QUEBRA) return r;
                }
            }
            return QUEBRA;
        }
    }
    if (temProx) {
        for (ent *e = c; e; e = e->next) {
            if (e->type != T_NEXT) continue;
            busca(e);
            if (e->children) {
                xmlChar *r = lista_resolve(e->children, pub, sys, prof + 1);
                if (r && r != QUEBRA) return r;
                if (r == QUEBRA) return QUEBRA;
            }
        }
    }
    return 0;
}

static xmlChar *lista_resolve(ent *c, const xmlChar *pub, const xmlChar *sys, int prof) {
    xmlChar *npub = 0, *usys = 0;
    if (!pub && !sys) return 0;
    xmlChar *u = urn_pub(pub);
    if (u) {
        if (!sys) { npub = u; u = 0; }
        else { usys = urn_pub(sys); npub = u; u = 0; if (usys) { if (!igual(npub, usys)) { xml13_free(usys); usys = 0; } } }
    } else if (pub) npub = normaliza_pub(pub);
    if (!pub && sys && (u = urn_pub(sys))) { npub = u; sys = 0; }
    const xmlChar *ps = npub ? npub : pub;
    xmlChar *r = 0;
    for (; c; c = c->next) {
        if (c->type == T_CATALOG) {
            busca(c);
            if (c->children) {
                r = resolve_entradas(c->children, ps, usys ? 0 : sys, prof);
                if (r == QUEBRA) break;
                if (r) break;
            }
        }
    }
    xml13_free(npub);
    xml13_free(usys);
    return r;
}

static xmlChar *resolve_uri_entradas(ent *c, const xmlChar *uri, int prof) {
    if (prof > MAX_PROF) return 0;
    int temDel = 0, temProx = 0;
    ent *rw = 0; size_t lrw = 0;
    for (ent *e = c; e; e = e->next) {
        switch (e->type) {
        case T_URI: if (igual(uri, e->name)) return xml13_strdup((const char *)e->URL); break;
        case T_REWRITE_URI: {
            size_t l = e->name ? strlen((const char *)e->name) : 0;
            if (l > lrw && prefixo(uri, e->name)) { lrw = l; rw = e; }
            break;
        }
        case T_DELEGATE_URI: if (prefixo(uri, e->name)) temDel++; break;
        case T_NEXT: temProx++; break;
        }
    }
    if (rw) {
        xml13_buf b = {0};
        xml13_buf_str(&b, (const char *)rw->URL);
        xml13_buf_str(&b, (const char *)uri + lrw);
        xmlChar *r = xml13_strdup(b.p ? b.p : "");
        free(b.p);
        return r;
    }
    if (temDel) {
        for (ent *e = c; e; e = e->next) {
            if (e->type != T_DELEGATE_URI || !prefixo(uri, e->name)) continue;
            busca(e);
            if (e->children) {
                xmlChar *r = lista_resolve_uri(e->children, uri, prof + 1);
                if (r && r != QUEBRA) return r;
            }
        }
        return QUEBRA;
    }
    if (temProx)
        for (ent *e = c; e; e = e->next) {
            if (e->type != T_NEXT) continue;
            busca(e);
            if (e->children) {
                xmlChar *r = lista_resolve_uri(e->children, uri, prof + 1);
                if (r) return r;
            }
        }
    return 0;
}
static xmlChar *lista_resolve_uri(ent *c, const xmlChar *uri, int prof) {
    if (!uri) return 0;
    if (prefixo(uri, (const xmlChar *)"urn:publicid:")) {
        xmlChar *p = urn_pub(uri);
        xmlChar *r = lista_resolve(c, p, 0, prof);
        xml13_free(p);
        return r;
    }
    for (; c; c = c->next) {
        if (c->type != T_CATALOG) continue;
        busca(c);
        if (c->children) {
            xmlChar *r = resolve_uri_entradas(c->children, uri, prof);
            if (r) return r;
        }
    }
    return 0;
}
static xmlChar *sem_quebra(xmlChar *r) { return r == QUEBRA ? 0 : r; }

/* ---------------------------------------------------------------- SGML */
static const struct { const char *nome; int tipo; } g_sgml[] = {
    {"SYSTEM", S_SYSTEM}, {"PUBLIC", S_PUBLIC}, {"DELEGATE", S_DELEGATE}, {"ENTITY", S_ENTITY},
    {"DOCTYPE", S_DOCTYPE}, {"LINKTYPE", S_LINKTYPE}, {"NOTATION", S_NOTATION}, {"SGMLDECL", S_SGMLDECL},
    {"DOCUMENT", S_DOCUMENT}, {"CATALOG", S_CATALOG}, {"BASE", S_BASE},
};
static int sgml_tipo(const xmlChar *nome) {
    for (unsigned i = 0; i < sizeof g_sgml / sizeof g_sgml[0]; i++) if (igual(nome, (const xmlChar *)g_sgml[i].nome)) return g_sgml[i].tipo;
    return T_NONE;
}
static ent *sgml_acha(xmlCatalogPtr c, const xmlChar *nome) {
    for (ent *e = c->sgml; e; e = e->next) if (igual(e->name, nome)) return e;
    return 0;
}
static int sgml_add(xmlCatalogPtr c, ent *e) {
    if (!e) return -1;
    if (sgml_acha(c, e->name)) { livre(e); return -1; }
    anexa(&c->sgml, e);
    return 0;
}

static const xmlChar *sgml_publico(xmlCatalogPtr c, const xmlChar *pub) {
    if (!c || !pub) return 0;
    xmlChar *n = normaliza_pub(pub);
    ent *e = sgml_acha(c, n ? n : pub);
    xml13_free(n);
    return e && e->type == S_PUBLIC ? e->URL : 0;
}
static const xmlChar *sgml_sistema(xmlCatalogPtr c, const xmlChar *sys) {
    if (!c || !sys) return 0;
    ent *e = sgml_acha(c, sys);
    return e && e->type == S_SYSTEM ? e->URL : 0;
}
static const xmlChar *sgml_resolve(xmlCatalogPtr c, const xmlChar *pub, const xmlChar *sys) {
    const xmlChar *r = pub ? sgml_publico(c, pub) : 0;
    if (r) return r;
    return sys ? sgml_sistema(c, sys) : 0;
}

static char *le_tudo(const char *arquivo, size_t *tam) {
    const char *p = arquivo;
    if (!strncmp(p, "file://localhost/", 17)) p += 16;
    else if (!strncmp(p, "file:///", 8)) p += 7;
    int fd = open(p, 0);
    if (fd < 0) return 0;
    xml13_buf b = {0};
    char tmp[4096];
    long n;
    while ((n = read(fd, tmp, sizeof tmp)) > 0) xml13_buf_put(&b, tmp, (size_t)n);
    close(fd);
    if (!b.p) b.p = calloc(1, 1);
    if (tam) *tam = b.n;
    return b.p;
}

static const char *sg_branco(const char *p) {
    for (;;) {
        while (*p && branco(*p)) p++;
        if (p[0] == '-' && p[1] == '-') {          /* comentário -- ... -- */
            p += 2;
            while (*p && !(p[0] == '-' && p[1] == '-')) p++;
            if (*p) p += 2;
            continue;
        }
        return p;
    }
}
static xmlChar *sg_literal(const char **pp) {
    const char *p = *pp;
    xml13_buf b = {0};
    if (*p == '"' || *p == '\'') {
        char q = *p++;
        while (*p && *p != q) xml13_buf_ch(&b, *p++);
        if (*p != q) { free(b.p); return 0; }
        p++;
    } else {
        while (*p && !branco(*p)) xml13_buf_ch(&b, *p++);
    }
    *pp = p;
    xmlChar *r = xml13_strdup(b.p ? b.p : "");
    free(b.p);
    return r;
}
static xmlChar *sg_nome(const char **pp) {
    const char *p = *pp;
    xml13_buf b = {0};
    while (*p && (( *p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || *p == '.' ||
                  *p == '-' || *p == '_' || *p == ':'))
        xml13_buf_ch(&b, *p++);
    *pp = p;
    if (!b.p) return 0;
    xmlChar *r = xml13_strdup(b.p);
    free(b.p);
    return r;
}

static int expande(xmlCatalogPtr c, const char *arquivo);
static int le_sgml(xmlCatalogPtr c, const char *txt, const char *arquivo, int super) {
    xmlChar *base = xml13_strdup(arquivo);
    const char *p = txt;
    int erro = 0;
    for (;;) {
        p = sg_branco(p);
        if (!*p) break;
        xmlChar *kw = sg_nome(&p);
        if (!kw) { erro = 1; break; }
        int tipo = T_NONE;
        const char *k = (const char *)kw;
        if (!strcmp(k, "SYSTEM")) tipo = S_SYSTEM;
        else if (!strcmp(k, "PUBLIC")) tipo = S_PUBLIC;
        else if (!strcmp(k, "DELEGATE")) tipo = S_DELEGATE;
        else if (!strcmp(k, "ENTITY")) tipo = S_ENTITY;
        else if (!strcmp(k, "DOCTYPE")) tipo = S_DOCTYPE;
        else if (!strcmp(k, "LINKTYPE")) tipo = S_LINKTYPE;
        else if (!strcmp(k, "NOTATION")) tipo = S_NOTATION;
        else if (!strcmp(k, "SGMLDECL")) tipo = S_SGMLDECL;
        else if (!strcmp(k, "DOCUMENT")) tipo = S_DOCUMENT;
        else if (!strcmp(k, "CATALOG")) tipo = S_CATALOG;
        else if (!strcmp(k, "BASE")) tipo = S_BASE;
        else if (!strcmp(k, "OVERRIDE")) {
            p = sg_branco(p);
            xmlChar *v = sg_nome(&p);
            xml13_free(v);
            xml13_free(kw);
            continue;
        }
        xml13_free(kw);
        if (tipo == T_NONE) { erro = 1; break; }
        xmlChar *nome = 0, *sysid = 0;
        p = sg_branco(p);
        switch (tipo) {
        case S_ENTITY:
            if (*p == '%') { tipo = S_PENTITY; p++; }
            nome = sg_nome(&p);
            p = sg_branco(p);
            sysid = sg_literal(&p);
            break;
        case S_PUBLIC: case S_DELEGATE: {
            xmlChar *pu = sg_literal(&p);
            nome = normaliza_pub(pu);
            xml13_free(pu);
            p = sg_branco(p);
            sysid = sg_literal(&p);
            break;
        }
        case S_SYSTEM:
            nome = sg_literal(&p);
            p = sg_branco(p);
            sysid = sg_literal(&p);
            break;
        case S_DOCTYPE: case S_LINKTYPE: case S_NOTATION:
            nome = sg_nome(&p);
            p = sg_branco(p);
            sysid = sg_literal(&p);
            break;
        case S_BASE:
            nome = sg_literal(&p);
            break;
        default:
            sysid = sg_literal(&p);
        }
        if ((tipo != S_BASE && !sysid) || ((tipo == S_PUBLIC || tipo == S_SYSTEM || tipo == S_DELEGATE ||
             tipo == S_ENTITY || tipo == S_PENTITY || tipo == S_BASE) && !nome)) {
            xml13_free(nome); xml13_free(sysid);
            erro = 1;
            break;
        }
        if (tipo == S_BASE) {
            xml13_free(base);
            base = nome;
            nome = 0;
        } else if (tipo == S_CATALOG) {
            if (super) sgml_add(c, novo(S_CATALOG, sysid, sysid, 0, PREFER_NONE, 0));
            else {
                xmlChar *f = uri_base(sysid, base);
                if (f) { expande(c, (const char *)f); xml13_free(f); }
            }
        } else {
            xmlChar *f = uri_base(sysid, base);
            if (f) {
                ent *e = novo(tipo, nome ? nome : sysid, sysid, f, PREFER_NONE, 0);
                sgml_add(c, e);
                xml13_free(f);
            }
        }
        xml13_free(nome); xml13_free(sysid);
    }
    xml13_free(base);
    return erro ? -1 : 0;
}

/* ---------------------------------------------------------------- API de catálogos isolados */
xmlCatalogPtr xmlNewCatalog(int sgml) { return cat_novo(sgml ? CAT_SGML : CAT_XML, g_prefer); }
void xmlFreeCatalog(xmlCatalogPtr c) {
    if (!c) return;
    livre_lista(c->xml);
    livre_lista(c->sgml);
    free(c);
}

xmlCatalogPtr xmlLoadACatalog(const char *filename) {
    if (!filename) return 0;
    size_t n;
    char *txt = le_tudo(filename, &n);
    if (!txt) return 0;
    const char *p = txt;
    while (*p && branco(*p)) p++;
    xmlCatalogPtr c;
    if (*p != '<') {
        c = cat_novo(CAT_SGML, g_prefer);
        if (c && le_sgml(c, txt, filename, 0) < 0) { xmlFreeCatalog(c); c = 0; }
    } else {
        c = cat_novo(CAT_XML, g_prefer);
        if (c) c->xml = novo(T_CATALOG, 0, 0, (const xmlChar *)filename, g_prefer, 0);
    }
    free(txt);
    return c;
}
xmlCatalogPtr xmlLoadSGMLSuperCatalog(const char *filename) {
    if (!filename) return 0;
    char *txt = le_tudo(filename, 0);
    if (!txt) return 0;
    xmlCatalogPtr c = cat_novo(CAT_SGML, g_prefer);
    if (c && le_sgml(c, txt, filename, 1) < 0) { xmlFreeCatalog(c); c = 0; }
    free(txt);
    return c;
}
static int expande(xmlCatalogPtr c, const char *arquivo) {
    if (!c || !arquivo) return -1;
    if (c->type == CAT_SGML) {
        char *txt = le_tudo(arquivo, 0);
        if (!txt) return -1;
        int r = le_sgml(c, txt, arquivo, 0);
        free(txt);
        return r;
    }
    anexa(&c->xml, novo(T_CATALOG, 0, 0, (const xmlChar *)arquivo, g_prefer, 0));
    return 0;
}

static int tipo_xml(const xmlChar *t) {
    static const struct { const char *n; int t; } m[] = {
        {"system", T_SYSTEM}, {"public", T_PUBLIC}, {"rewriteSystem", T_REWRITE_SYSTEM},
        {"delegatePublic", T_DELEGATE_PUBLIC}, {"delegateSystem", T_DELEGATE_SYSTEM}, {"uri", T_URI},
        {"rewriteURI", T_REWRITE_URI}, {"delegateURI", T_DELEGATE_URI}, {"nextCatalog", T_NEXT},
        {"catalog", T_CATALOG},
    };
    for (unsigned i = 0; i < sizeof m / sizeof m[0]; i++) if (igual(t, (const xmlChar *)m[i].n)) return m[i].t;
    return T_NONE;
}

int xmlACatalogAdd(xmlCatalogPtr c, const xmlChar *type, const xmlChar *orig, const xmlChar *replace) {
    if (!c) return -1;
    if (c->type == CAT_XML) {
        ent *top = c->xml;
        if (!top || (top->type != T_CATALOG && top->type != T_BROKEN)) return -1;
        if (!top->children) busca(top);
        int t = tipo_xml(type);
        if (t == T_NONE) { dbg("Failed to add unknown element %s to catalog\n", (const char *)type, 0); return -1; }
        ent *cur = top->children;
        for (; cur; cur = cur->next) {
            if (orig && cur->type == t && igual(orig, cur->name)) {
                xml13_free(cur->value); xml13_free(cur->URL);
                cur->value = replace ? xml13_strdup((const char *)replace) : 0;
                cur->URL = replace ? xml13_strdup((const char *)replace) : 0;
                return 0;
            }
            if (!cur->next) break;
        }
        ent *e = novo(t, orig, replace, 0, top->prefer, 0);
        if (!e) return -1;
        if (!cur) top->children = e; else cur->next = e;
        return 0;
    }
    int t = sgml_tipo(type);
    if (t == T_NONE) return -1;
    return sgml_add(c, novo(t, orig, replace, 0, PREFER_NONE, 0));
}
int xmlACatalogRemove(xmlCatalogPtr c, const xmlChar *value) {
    if (!c || !value) return -1;
    if (c->type == CAT_XML) {
        ent *top = c->xml;
        if (!top || (top->type != T_CATALOG && top->type != T_BROKEN)) return -1;
        if (!top->children) busca(top);
        for (ent *e = top->children; e; e = e->next)
            if ((e->name && igual(value, e->name)) || igual(value, e->value)) {
                dbg("Removing element %s from catalog\n", (const char *)(e->name ? e->name : e->value), 0);
                e->type = T_REMOVED;
            }
        return 0;
    }
    ent **pp = &c->sgml;
    for (; *pp; pp = &(*pp)->next)
        if (igual((*pp)->name, value)) { ent *e = *pp; *pp = e->next; livre(e); return 1; }
    return -1;
}
xmlChar *xmlACatalogResolve(xmlCatalogPtr c, const xmlChar *pub, const xmlChar *sys) {
    if ((!pub && !sys) || !c) return 0;
    dbg(pub ? "Resolve: pubID %s sysID %s\n" : "Resolve: sysID %s%s\n", pub ? (const char *)pub : (const char *)sys,
        pub ? (sys ? (const char *)sys : "") : "");
    if (c->type == CAT_XML) return sem_quebra(lista_resolve(c->xml, pub, sys, 0));
    const xmlChar *r = sgml_resolve(c, pub, sys);
    return r ? xml13_strdup((const char *)r) : 0;
}
xmlChar *xmlACatalogResolvePublic(xmlCatalogPtr c, const xmlChar *pub) {
    if (!pub || !c) return 0;
    if (c->type == CAT_XML) return sem_quebra(lista_resolve(c->xml, pub, 0, 0));
    const xmlChar *r = sgml_publico(c, pub);
    return r ? xml13_strdup((const char *)r) : 0;
}
xmlChar *xmlACatalogResolveSystem(xmlCatalogPtr c, const xmlChar *sys) {
    if (!sys || !c) return 0;
    if (c->type == CAT_XML) return sem_quebra(lista_resolve(c->xml, 0, sys, 0));
    const xmlChar *r = sgml_sistema(c, sys);
    return r ? xml13_strdup((const char *)r) : 0;
}
xmlChar *xmlACatalogResolveURI(xmlCatalogPtr c, const xmlChar *uri) {
    if (!uri || !c) return 0;
    if (c->type == CAT_XML) return sem_quebra(lista_resolve_uri(c->xml, uri, 0));
    const xmlChar *r = sgml_resolve(c, 0, uri);
    return r ? xml13_strdup((const char *)r) : 0;
}
int xmlCatalogIsEmpty(xmlCatalogPtr c) {
    if (!c) return -1;
    if (c->type == CAT_XML) {
        if (!c->xml) return 1;
        if (c->xml->type != T_CATALOG && c->xml->type != T_BROKEN) return -1;
        return c->xml->children ? 0 : 1;
    }
    return c->sgml ? 0 : 1;
}

/* dump: o catálogo XML no formato do xmlSaveFormatFileTo; o SGML uma entrada por linha */
static void esc_attr(FILE *o, const xmlChar *s) {
    for (; s && *s; s++) {
        if (*s == '&') fputs("&amp;", o);
        else if (*s == '<') fputs("&lt;", o);
        else if (*s == '>') fputs("&gt;", o);
        else if (*s == '"') fputs("&quot;", o);
        else fputc(*s, o);
    }
}
static void dump_xml_entradas(FILE *o, ent *e, ent *grupo, int ind) {
    static const struct { int t; const char *el, *a1, *a2; } m[] = {
        {T_PUBLIC, "public", "publicId", "uri"}, {T_SYSTEM, "system", "systemId", "uri"},
        {T_REWRITE_SYSTEM, "rewriteSystem", "systemIdStartString", "rewritePrefix"},
        {T_DELEGATE_PUBLIC, "delegatePublic", "publicIdStartString", "catalog"},
        {T_DELEGATE_SYSTEM, "delegateSystem", "systemIdStartString", "catalog"}, {T_URI, "uri", "name", "uri"},
        {T_REWRITE_URI, "rewriteURI", "uriStartString", "rewritePrefix"},
        {T_DELEGATE_URI, "delegateURI", "uriStartString", "catalog"}, {T_NEXT, "nextCatalog", 0, "catalog"},
    };
    for (; e; e = e->next) {
        if (e->group != grupo) continue;
        if (e->type == T_GROUP) {
            for (int i = 0; i < ind; i++) fputs("  ", o);
            fputs("<group", o);
            if (e->prefer == PREFER_PUBLIC) fputs(" prefer=\"public\"", o);
            else if (e->prefer == PREFER_SYSTEM) fputs(" prefer=\"system\"", o);
            fputs(">\n", o);
            dump_xml_entradas(o, e->next, e, ind + 1);
            for (int i = 0; i < ind; i++) fputs("  ", o);
            fputs("</group>\n", o);
            continue;
        }
        for (unsigned i = 0; i < sizeof m / sizeof m[0]; i++) {
            if (m[i].t != e->type) continue;
            for (int k = 0; k < ind; k++) fputs("  ", o);
            fprintf(o, "<%s", m[i].el);
            if (m[i].a1) { fprintf(o, " %s=\"", m[i].a1); esc_attr(o, e->name); fputc('"', o); }
            fprintf(o, " %s=\"", m[i].a2);
            esc_attr(o, e->value ? e->value : e->URL);
            fputs("\"/>\n", o);
        }
    }
}
void xmlACatalogDump(xmlCatalogPtr c, FILE *out) {
    if (!c || !out) return;
    if (c->type == CAT_XML) {
        fputs("<?xml version=\"1.0\"?>\n<!DOCTYPE catalog PUBLIC \"-//OASIS//DTD Entity Resolution XML Catalog V1.0//EN\" "
              "\"http://www.oasis-open.org/committees/entity/release/1.0/catalog.dtd\">\n", out);
        fprintf(out, "<catalog xmlns=\"%s\"", NS_CAT);
        ent *top = c->xml;
        if (top && (top->type == T_CATALOG || top->type == T_BROKEN) && top->children) {
            fputs(">\n", out);
            dump_xml_entradas(out, top->children, 0, 1);
            fputs("</catalog>\n", out);
        } else fputs("/>\n", out);
        return;
    }
    for (ent *e = c->sgml; e; e = e->next) {
        const char *k = 0;
        switch (e->type) {
        case S_ENTITY: k = "ENTITY "; break;
        case S_PENTITY: k = "ENTITY %"; break;
        case S_DOCTYPE: k = "DOCTYPE "; break;
        case S_LINKTYPE: k = "LINKTYPE "; break;
        case S_NOTATION: k = "NOTATION "; break;
        case S_PUBLIC: k = "PUBLIC "; break;
        case S_SYSTEM: k = "SYSTEM "; break;
        case S_DELEGATE: k = "DELEGATE "; break;
        case S_BASE: k = "BASE "; break;
        case S_CATALOG: k = "CATALOG "; break;
        case S_DOCUMENT: k = "DOCUMENT "; break;
        case S_SGMLDECL: k = "SGMLDECL "; break;
        default: continue;
        }
        fputs(k, out);
        switch (e->type) {
        case S_ENTITY: case S_PENTITY: case S_DOCTYPE: case S_LINKTYPE: case S_NOTATION:
            fprintf(out, "%s", e->name); break;
        case S_PUBLIC: case S_SYSTEM: case S_SGMLDECL: case S_DOCUMENT: case S_CATALOG: case S_BASE: case S_DELEGATE:
            fprintf(out, "\"%s\"", e->name); break;
        }
        switch (e->type) {
        case S_ENTITY: case S_PENTITY: case S_DOCTYPE: case S_LINKTYPE: case S_NOTATION: case S_PUBLIC:
        case S_SYSTEM: case S_DELEGATE:
            fprintf(out, " \"%s\"", e->value ? (const char *)e->value : ""); break;
        }
        fputc('\n', out);
    }
}

/* SGML -> XML: PUBLIC/ENTITY/DOCTYPE/... viram public, SYSTEM system, DELEGATE delegatePublic, CATALOG catalog */
int xmlConvertSGMLCatalog(xmlCatalogPtr c) {
    if (!c || c->type != CAT_SGML) return -1;
    if (!c->xml) c->xml = novo(T_CATALOG, 0, 0, 0, g_prefer, 0);
    ent *top = c->xml;
    ent *e = c->sgml;
    c->sgml = 0;
    while (e) {
        ent *n = e->next;
        e->next = 0;
        int t;
        switch (e->type) {
        case S_ENTITY: case S_PENTITY: case S_DOCTYPE: case S_LINKTYPE: case S_NOTATION: case S_PUBLIC: t = T_PUBLIC; break;
        case S_SYSTEM: t = T_SYSTEM; break;
        case S_DELEGATE: t = T_DELEGATE_PUBLIC; break;
        case S_CATALOG: t = T_CATALOG; break;
        default: t = T_NONE;
        }
        if (t == T_NONE) livre(e);
        else {
            e->type = t;
            e->prefer = g_prefer;
            dbg("Converting SGML catalog to XML\n", 0, 0);
            anexa(&top->children, e);
        }
        e = n;
    }
    c->type = CAT_XML;
    return 0;
}

/* ---------------------------------------------------------------- catálogo padrão */
void xmlInitializeCatalog(void) {
    if (g_init) return;
    g_init = 1;
    if (getenv("XML_DEBUG_CATALOG")) g_debug = 1;
    if (g_padrao) return;
    const char *lista = getenv("XML_CATALOG_FILES");
    if (!lista) lista = "file:///etc/xml/catalog";
    xmlCatalogPtr c = cat_novo(CAT_XML, g_prefer);
    if (!c) return;
    const char *p = lista;
    while (*p) {
        while (branco(*p)) p++;
        const char *i = p;
        while (*p && !branco(*p)) p++;
        if (p > i) {
            xmlChar *f = xml13_strndup(i, (size_t)(p - i));
            anexa(&c->xml, novo(T_CATALOG, 0, 0, f, g_prefer, 0));
            xml13_free(f);
        }
    }
    g_padrao = c;
}
int xmlLoadCatalog(const char *filename) {
    if (!filename) return -1;
    if (!g_init) { g_init = 1; if (getenv("XML_DEBUG_CATALOG")) g_debug = 1; }
    if (!g_padrao) {
        xmlCatalogPtr c = xmlLoadACatalog(filename);
        if (!c) return -1;
        g_padrao = c;
        return 0;
    }
    return expande(g_padrao, filename);
}
void xmlLoadCatalogs(const char *paths) {
    if (!paths) return;
    const char *p = paths;
    while (*p) {
        while (branco(*p)) p++;
        const char *i = p;
        while (*p && *p != ':' && !branco(*p)) p++;
        if (p > i) {
            char *f = malloc((size_t)(p - i) + 1);
            if (f) { memcpy(f, i, (size_t)(p - i)); f[p - i] = 0; xmlLoadCatalog(f); free(f); }
        }
        while (*p == ':' || branco(*p)) p++;
    }
}
void xmlCatalogCleanup(void) {
    if (g_debug) xml13_erro("Catalogs cleanup\n");
    xmlFreeCatalog(g_padrao);
    g_padrao = 0;
    g_debug = 0;
    g_init = 0;
}
xmlChar *xmlCatalogResolveSystem(const xmlChar *sys) { if (!g_init) xmlInitializeCatalog(); return xmlACatalogResolveSystem(g_padrao, sys); }
xmlChar *xmlCatalogResolvePublic(const xmlChar *pub) { if (!g_init) xmlInitializeCatalog(); return xmlACatalogResolvePublic(g_padrao, pub); }
xmlChar *xmlCatalogResolve(const xmlChar *pub, const xmlChar *sys) { if (!g_init) xmlInitializeCatalog(); return xmlACatalogResolve(g_padrao, pub, sys); }
xmlChar *xmlCatalogResolveURI(const xmlChar *uri) { if (!g_init) xmlInitializeCatalog(); return xmlACatalogResolveURI(g_padrao, uri); }
void xmlCatalogDump(FILE *out) {
    if (!out) return;
    if (!g_init) xmlInitializeCatalog();
    xmlACatalogDump(g_padrao, out);
}
int xmlCatalogAdd(const xmlChar *type, const xmlChar *orig, const xmlChar *replace) {
    if (!g_init) { g_init = 1; if (getenv("XML_DEBUG_CATALOG")) g_debug = 1; }
    if (!g_padrao && igual(type, (const xmlChar *)"catalog")) {
        g_padrao = cat_novo(CAT_XML, g_prefer);
        if (!g_padrao) return -1;
        g_padrao->xml = novo(T_CATALOG, 0, 0, orig, g_prefer, 0);
        return 0;
    }
    if (!g_padrao) { g_init = 0; xmlInitializeCatalog(); }
    return xmlACatalogAdd(g_padrao, type, orig, replace);
}
int xmlCatalogRemove(const xmlChar *value) { if (!g_init) xmlInitializeCatalog(); return xmlACatalogRemove(g_padrao, value); }
int xmlCatalogConvert(void) { if (!g_init) xmlInitializeCatalog(); return xmlConvertSGMLCatalog(g_padrao); }

/* as duas consultas obsoletas devolvem um buffer estático, como na 2.9 */
static int av_gp, av_gs;
const xmlChar *xmlCatalogGetSystem(const xmlChar *sys) {
    static xmlChar res[1000];
    if (!av_gs) { av_gs = 1; xml13_erro("Use of deprecated xmlCatalogGetSystem() call\n"); }
    if (!sys) return 0;
    if (!g_init) xmlInitializeCatalog();
    if (!g_padrao) return 0;
    xmlChar *r = g_padrao->type == CAT_XML ? lista_resolve(g_padrao->xml, 0, sys, 0) : 0;
    if (r && r != QUEBRA) { snprintf((char *)res, sizeof res - 1, "%s", (const char *)r); xml13_free(r); return res; }
    return sgml_sistema(g_padrao, sys);
}
const xmlChar *xmlCatalogGetPublic(const xmlChar *pub) {
    static xmlChar res[1000];
    if (!av_gp) { av_gp = 1; xml13_erro("Use of deprecated xmlCatalogGetPublic() call\n"); }
    if (!pub) return 0;
    if (!g_init) xmlInitializeCatalog();
    if (!g_padrao) return 0;
    xmlChar *r = g_padrao->type == CAT_XML ? lista_resolve(g_padrao->xml, pub, 0, 0) : 0;
    if (r && r != QUEBRA) { snprintf((char *)res, sizeof res - 1, "%s", (const char *)r); xml13_free(r); return res; }
    return sgml_publico(g_padrao, pub);
}

int xmlCatalogSetDebug(int level) {
    int ant = g_debug;
    g_debug = level < 0 ? 0 : level;
    return ant;
}
int xmlCatalogSetDefaultPrefer(int prefer) {
    int ant = g_prefer;
    if (prefer == PREFER_NONE) return ant;
    if (g_debug) xml13_erro(prefer == PREFER_PUBLIC ? "Setting catalog preference to PUBLIC\n" :
                            prefer == PREFER_SYSTEM ? "Setting catalog preference to SYSTEM\n" : "");
    if (prefer == PREFER_PUBLIC || prefer == PREFER_SYSTEM) g_prefer = prefer;
    return ant;
}
void xmlCatalogSetDefaults(int allow) {
    if (g_debug) {
        static const char *const m[] = {"Disabling catalog usage\n", "Allowing only global catalogs\n",
                                        "Allowing only catalogs from the document\n", "Allowing all catalogs\n"};
        if (allow >= 0 && allow <= 3) xml13_erro("%s", m[allow]);
    }
    g_allow = allow;
}
int xmlCatalogGetDefaults(void) { return g_allow; }

/* catálogos locais do documento (<?oasis-xml-catalog?>): lista de referências */
void *xmlCatalogAddLocal(void *catalogs, const xmlChar *URL) {
    if (!g_init) xmlInitializeCatalog();
    if (!URL) return catalogs;
    if (g_debug) xml13_erro("Adding document catalog %s\n", URL);
    ent *e = novo(T_CATALOG, 0, URL, 0, g_prefer, 0);
    if (!e) return catalogs;
    if (!catalogs) return e;
    ent *c = catalogs;
    while (c->next) c = c->next;
    c->next = e;
    return catalogs;
}
void xmlCatalogFreeLocal(void *catalogs) { livre_lista(catalogs); }
xmlChar *xmlCatalogLocalResolve(void *catalogs, const xmlChar *pub, const xmlChar *sys) {
    if (!g_init) xmlInitializeCatalog();
    if ((!pub && !sys) || !catalogs) return 0;
    return sem_quebra(lista_resolve(catalogs, pub, sys, 0));
}
xmlChar *xmlCatalogLocalResolveURI(void *catalogs, const xmlChar *URI) {
    if (!g_init) xmlInitializeCatalog();
    if (!URI || !catalogs) return 0;
    return sem_quebra(lista_resolve_uri(catalogs, URI, 0));
}
