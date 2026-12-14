/*
 * mOS libSystem — NSXMLDTD e NSXMLDTDNode (onda 7 da cobertura), com as assinaturas de NSXMLDTD.h e NSXMLDTDNode.h.
 *
 * O NSXMLNode de xmldom.c guarda a árvore numa estrutura própria; as duas classes daqui herdam dele, mas guardam o
 * estado no dicionário do objeto (cx_pb_bag) e respondem elas mesmas aos acessores de nó (kind, name, stringValue,
 * children, parent, XMLString...), sem depender do layout interno de xmldom.c.
 *
 * O parser lê as quatro declarações de DTD (<!ELEMENT>, <!ATTLIST>, <!ENTITY> e <!NOTATION>), pulando comentários,
 * instruções de processamento e referências a entidades de parâmetro entre elas, e classifica cada nó como o
 * NSXMLDTDNode do macOS: o kind do NSXMLNode (declaração de entidade, de atributo, de elemento, de notação) e o
 * DTDKind (entidade geral/externa/não analisada/de parâmetro, tipo do atributo, modelo do elemento). A lista de
 * atributos vira um nó por atributo, como no libxml2 do macOS. objectValue é o valor da entidade, o padrão do atributo
 * ou o modelo de conteúdo do elemento; a notação não tem valor.
 */
#include "foundation.h"
#include "libc.h"

id objc_autorelease(id o);
id objc_retain(id o);
void objc_release(id o);
id cx_pb_bag(id o);
char *strstr(const char *h, const char *n);

#define DEF(name) cx_class_t name##_c __asm__("OBJC_CLASS_$_" #name); cx_class_t name##_m __asm__("OBJC_METACLASS_$_" #name);
DEF(NSXMLDTD) DEF(NSXMLDTDNode)

/* NSXMLNodeKind */
enum { K_DTD = 8, K_ENTITY_DECL = 9, K_ATTR_DECL = 10, K_ELEMENT_DECL = 11, K_NOTATION_DECL = 12 };
/* NSXMLDTDNodeKind */
enum {
    D_ENT_GENERAL = 1, D_ENT_PARSED, D_ENT_UNPARSED, D_ENT_PARAMETER, D_ENT_PREDEFINED,
    D_ATT_CDATA, D_ATT_ID, D_ATT_IDREF, D_ATT_IDREFS, D_ATT_ENTITY, D_ATT_ENTITIES, D_ATT_NMTOKEN, D_ATT_NMTOKENS,
    D_ATT_ENUM, D_ATT_NOTATION,
    D_EL_UNDEFINED, D_EL_EMPTY, D_EL_ANY, D_EL_MIXED, D_EL_ELEMENT
};

static id cls(const char *n) { return (id)cx_class_named(n); }
static BOOL is_kind(id o, cx_class_t *k) { return o && k && cx_is_subclass(object_getClass(o), k); }

static id bget(id o, const char *k) { return o ? MSG(id, cx_pb_bag(o), "objectForKey:", cx_str(k)) : 0; }
static void bput(id o, const char *k, id v) {
    if (v) MSG(void, cx_pb_bag(o), "setObject:forKey:", v, cx_str(k));
    else MSG(void, cx_pb_bag(o), "removeObjectForKey:", cx_str(k));
}
static void bput_copy(id o, const char *k, id v) { id cp = v ? MSG0(id, v, "copy") : 0; bput(o, k, cp); if (cp) objc_release(cp); }
static void bput_c(id o, const char *k, const char *v) { bput(o, k, v ? cx_str(v) : 0); }
static long bget_l(id o, const char *k, long dflt) { id v = bget(o, k); return v ? MSG0(long, v, "longValue") : dflt; }
static void bput_l(id o, const char *k, long v) { bput(o, k, MSG(id, cls("NSNumber"), "numberWithLong:", v)); }
static void bput_weak(id o, const char *k, id v) { bput(o, k, v ? MSG(id, cls("NSValue"), "valueWithPointer:", (void *)v) : 0); }
static id bget_weak(id o, const char *k) { id v = bget(o, k); return v ? (id)MSG0(void *, v, "pointerValue") : 0; }
static const char *bget_c(id o, const char *k) { id v = bget(o, k); return v ? cx_cstr(v) : 0; }

/* ---------------------------------------------------------------- texto acumulado */
typedef struct { char *b; size_t n, cap; } sb_t;
static void sb_add_n(sb_t *s, const char *t, size_t n) {
    if (s->n + n + 1 > s->cap) {
        size_t nc = (s->n + n + 1) * 2;
        char *nb = realloc(s->b, nc);
        if (!nb) return;
        s->b = nb; s->cap = nc;
    }
    memcpy(s->b + s->n, t, n);
    s->n += n;
    s->b[s->n] = 0;
}
static void sb_add(sb_t *s, const char *t) { if (t) sb_add_n(s, t, strlen(t)); }
static void sb_quoted(sb_t *s, const char *t) {
    const char *q = t && strchr(t, '"') ? "'" : "\"";        /* valor com aspas duplas vai entre simples */
    sb_add(s, q); sb_add(s, t ? t : ""); sb_add(s, q);
}
static id sb_take(sb_t *s) { id r = cx_str(s->b ? s->b : ""); free(s->b); return r; }

/* ---------------------------------------------------------------- leitor */
typedef struct { const char *p, *e; } cur_t;
static int is_ws(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
static void skip_ws(cur_t *c) { while (c->p < c->e && is_ws(*c->p)) c->p++; }
static int at(cur_t *c, const char *lit) { size_t n = strlen(lit); return (size_t)(c->e - c->p) >= n && !strncmp(c->p, lit, n); }
static char *dup_n(const char *s, size_t n) { char *r = malloc(n + 1); if (r) { memcpy(r, s, n); r[n] = 0; } return r; }
static char *read_name(cur_t *c) {
    skip_ws(c);
    const char *s = c->p;
    while (c->p < c->e && !is_ws(*c->p) && *c->p != '>' && *c->p != '(' && *c->p != '"' && *c->p != '\'') c->p++;
    return c->p > s ? dup_n(s, (size_t)(c->p - s)) : 0;
}
static char *read_quoted(cur_t *c) {
    skip_ws(c);
    if (c->p >= c->e || (*c->p != '"' && *c->p != '\'')) return 0;
    char q = *c->p++;
    const char *s = c->p;
    while (c->p < c->e && *c->p != q) c->p++;
    if (c->p >= c->e) return 0;
    char *r = dup_n(s, (size_t)(c->p - s));
    c->p++;
    return r;
}
/* grupo entre parênteses (aninhado), com o sufixo ?, * ou + */
static char *read_group(cur_t *c) {
    skip_ws(c);
    if (c->p >= c->e || *c->p != '(') return 0;
    const char *s = c->p;
    int depth = 0;
    for (; c->p < c->e; c->p++) {
        if (*c->p == '(') depth++;
        else if (*c->p == ')' && --depth == 0) { c->p++; break; }
    }
    if (depth) return 0;
    if (c->p < c->e && (*c->p == '?' || *c->p == '*' || *c->p == '+')) c->p++;
    /* sem os espaços de dentro, como o libxml2 serializa o modelo */
    char *r = malloc((size_t)(c->p - s) + 1);
    if (!r) return 0;
    size_t k = 0;
    for (const char *t = s; t < c->p; t++) if (!is_ws(*t)) r[k++] = *t;
    r[k] = 0;
    return r;
}
static int end_decl(cur_t *c) { skip_ws(c); if (c->p < c->e && *c->p == '>') { c->p++; return 1; } return 0; }
/* fim da declaração a partir de "<!", respeitando aspas */
static const char *decl_end(const char *p, const char *e) {
    char q = 0;
    for (; p < e; p++) {
        if (q) { if (*p == q) q = 0; continue; }
        if (*p == '"' || *p == '\'') q = *p;
        else if (*p == '>') return p + 1;
    }
    return 0;
}

/* ---------------------------------------------------------------- nós */
static id new_node(long kind) {
    id n = cx_alloc_instance(&NSXMLDTDNode_c);
    bput_l(n, "kind", kind);
    return n;
}
static long att_kind(const char *t) {
    static const struct { const char *n; long k; } T[] = {
        {"CDATA", D_ATT_CDATA}, {"ID", D_ATT_ID}, {"IDREF", D_ATT_IDREF}, {"IDREFS", D_ATT_IDREFS},
        {"ENTITY", D_ATT_ENTITY}, {"ENTITIES", D_ATT_ENTITIES}, {"NMTOKEN", D_ATT_NMTOKEN}, {"NMTOKENS", D_ATT_NMTOKENS},
        {"NOTATION", D_ATT_NOTATION},
    };
    if (!t) return D_ATT_CDATA;
    if (t[0] == '(') return D_ATT_ENUM;
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++) if (!strcmp(t, T[i].n)) return T[i].k;
    return D_ATT_CDATA;
}

/* Lê uma declaração a partir de "<!" e acrescenta o(s) nó(s) a out (+1 cada). 0 se malformada. */
static int parse_decl(const char *s, const char *e, id out) {
    cur_t c = {s + 2, e};
    if (at(&c, "ELEMENT")) {
        c.p += 7;
        char *name = read_name(&c);
        if (!name) return 0;
        skip_ws(&c);
        char *model = 0;
        long dk = D_EL_UNDEFINED;
        if (at(&c, "EMPTY")) { model = dup_n("EMPTY", 5); c.p += 5; dk = D_EL_EMPTY; }
        else if (at(&c, "ANY")) { model = dup_n("ANY", 3); c.p += 3; dk = D_EL_ANY; }
        else if ((model = read_group(&c))) dk = strstr(model, "#PCDATA") ? D_EL_MIXED : D_EL_ELEMENT;
        if (!model || !end_decl(&c)) { free(name); free(model); return 0; }
        id n = new_node(K_ELEMENT_DECL);
        bput_c(n, "name", name); bput_c(n, "value", model); bput_l(n, "DTDKind", dk);
        MSG(void, out, "addObject:", n); objc_release(n);
        free(name); free(model);
        return 1;
    }
    if (at(&c, "ATTLIST")) {
        c.p += 7;
        char *el = read_name(&c);
        if (!el) return 0;
        int count = 0;
        for (;;) {
            if (end_decl(&c)) break;
            char *an = read_name(&c);
            if (!an) { free(el); return 0; }
            skip_ws(&c);
            char *type = c.p < c.e && *c.p == '(' ? read_group(&c) : read_name(&c);
            if (type && !strcmp(type, "NOTATION")) {          /* NOTATION (a|b): o grupo vem junto */
                char *g = read_group(&c);
                if (g) {
                    size_t ln = strlen(type) + strlen(g) + 2;
                    char *t2 = malloc(ln);
                    if (t2) { snprintf(t2, ln, "%s %s", type, g); free(type); type = t2; }
                    free(g);
                }
            }
            skip_ws(&c);
            char *def = 0, *val = 0;
            if (at(&c, "#REQUIRED")) { def = dup_n("#REQUIRED", 9); c.p += 9; }
            else if (at(&c, "#IMPLIED")) { def = dup_n("#IMPLIED", 8); c.p += 8; }
            else if (at(&c, "#FIXED")) { c.p += 6; val = read_quoted(&c); def = dup_n("#FIXED", 6); }
            else val = read_quoted(&c);
            if (!type || (!def && !val)) { free(an); free(type); free(def); free(val); free(el); return 0; }
            id n = new_node(K_ATTR_DECL);
            bput_c(n, "name", an); bput_c(n, "elementName", el); bput_c(n, "attrType", type);
            bput_c(n, "defaultDecl", def); bput_c(n, "value", val);
            bput_l(n, "DTDKind", att_kind(type));
            MSG(void, out, "addObject:", n); objc_release(n);
            free(an); free(type); free(def); free(val);
            count++;
        }
        free(el);
        return count > 0;
    }
    if (at(&c, "ENTITY")) {
        c.p += 6;
        skip_ws(&c);
        int param = 0;
        if (c.p < c.e && *c.p == '%') { param = 1; c.p++; }
        char *name = read_name(&c);
        if (!name) return 0;
        skip_ws(&c);
        char *value = 0, *pub = 0, *sys = 0, *ndata = 0;
        if (at(&c, "SYSTEM")) { c.p += 6; sys = read_quoted(&c); if (!sys) goto bad_ent; }
        else if (at(&c, "PUBLIC")) { c.p += 6; pub = read_quoted(&c); sys = read_quoted(&c); if (!pub || !sys) goto bad_ent; }
        else if (!(value = read_quoted(&c))) goto bad_ent;
        skip_ws(&c);
        if (sys && at(&c, "NDATA")) { c.p += 5; ndata = read_name(&c); if (!ndata) goto bad_ent; }
        if (!end_decl(&c)) goto bad_ent;
        {
            id n = new_node(K_ENTITY_DECL);
            long dk = param ? D_ENT_PARAMETER : ndata ? D_ENT_UNPARSED : sys ? D_ENT_PARSED : D_ENT_GENERAL;
            bput_c(n, "name", name); bput_c(n, "value", value); bput_c(n, "publicID", pub); bput_c(n, "systemID", sys);
            bput_c(n, "notationName", ndata); bput_l(n, "DTDKind", dk);
            MSG(void, out, "addObject:", n); objc_release(n);
        }
        free(name); free(value); free(pub); free(sys); free(ndata);
        return 1;
    bad_ent:
        free(name); free(value); free(pub); free(sys); free(ndata);
        return 0;
    }
    if (at(&c, "NOTATION")) {
        c.p += 8;
        char *name = read_name(&c);
        if (!name) return 0;
        skip_ws(&c);
        char *pub = 0, *sys = 0;
        int ok = 1;
        if (at(&c, "SYSTEM")) { c.p += 6; sys = read_quoted(&c); ok = sys != 0; }
        else if (at(&c, "PUBLIC")) { c.p += 6; pub = read_quoted(&c); ok = pub != 0; if (ok) sys = read_quoted(&c); }
        else ok = 0;
        if (ok) ok = end_decl(&c);
        if (ok) {
            id n = new_node(K_NOTATION_DECL);
            bput_c(n, "name", name); bput_c(n, "publicID", pub); bput_c(n, "systemID", sys);
            MSG(void, out, "addObject:", n); objc_release(n);
        }
        free(name); free(pub); free(sys);
        return ok;
    }
    return 0;
}

/* sequência de declarações (o subconjunto de uma DTD); 0 se algo não é DTD */
static int parse_dtd(const char *s, size_t len, id out) {
    const char *p = s, *e = s + len;
    if (len >= 3 && (u8)p[0] == 0xEF && (u8)p[1] == 0xBB && (u8)p[2] == 0xBF) p += 3;     /* BOM do UTF-8 */
    while (p < e) {
        while (p < e && is_ws(*p)) p++;
        if (p >= e) break;
        if ((size_t)(e - p) >= 4 && !strncmp(p, "<!--", 4)) {
            const char *q = p + 4;
            while (q + 2 < e && strncmp(q, "-->", 3)) q++;
            if (q + 2 >= e) return 0;
            p = q + 3;
        } else if ((size_t)(e - p) >= 2 && !strncmp(p, "<?", 2)) {
            const char *q = p + 2;
            while (q + 1 < e && strncmp(q, "?>", 2)) q++;
            if (q + 1 >= e) return 0;
            p = q + 2;
        } else if (*p == '%') {                                /* referência a entidade de parâmetro */
            const char *q = p + 1;
            while (q < e && *q != ';' && !is_ws(*q)) q++;
            if (q >= e || *q != ';') return 0;
            p = q + 1;
        } else if ((size_t)(e - p) >= 2 && p[0] == '<' && p[1] == '!') {
            const char *q = decl_end(p, e);
            if (!q || !parse_decl(p, q, out)) return 0;
            p = q;
        } else return 0;
    }
    return 1;
}

/* ---------------------------------------------------------------- serialização */
static id node_xml(id n) {
    long k = bget_l(n, "kind", K_ENTITY_DECL);
    const char *name = bget_c(n, "name"), *val = bget_c(n, "value");
    const char *pub = bget_c(n, "publicID"), *sys = bget_c(n, "systemID");
    sb_t s = {0};
    switch (k) {
    case K_ELEMENT_DECL:
        sb_add(&s, "<!ELEMENT "); sb_add(&s, name); sb_add(&s, " "); sb_add(&s, val ? val : "ANY"); sb_add(&s, ">");
        break;
    case K_ATTR_DECL: {
        const char *def = bget_c(n, "defaultDecl");
        sb_add(&s, "<!ATTLIST "); sb_add(&s, bget_c(n, "elementName")); sb_add(&s, " "); sb_add(&s, name);
        sb_add(&s, " "); sb_add(&s, bget_c(n, "attrType") ? bget_c(n, "attrType") : "CDATA");
        if (def) { sb_add(&s, " "); sb_add(&s, def); }
        if (val && (!def || !strcmp(def, "#FIXED"))) { sb_add(&s, " "); sb_quoted(&s, val); }
        sb_add(&s, ">");
        break;
    }
    case K_NOTATION_DECL:
        sb_add(&s, "<!NOTATION "); sb_add(&s, name);
        if (pub) { sb_add(&s, " PUBLIC "); sb_quoted(&s, pub); if (sys) { sb_add(&s, " "); sb_quoted(&s, sys); } }
        else { sb_add(&s, " SYSTEM "); sb_quoted(&s, sys); }
        sb_add(&s, ">");
        break;
    default: {                                                 /* entidade */
        const char *nd = bget_c(n, "notationName");
        sb_add(&s, "<!ENTITY ");
        if (bget_l(n, "DTDKind", D_ENT_GENERAL) == D_ENT_PARAMETER) sb_add(&s, "% ");
        sb_add(&s, name);
        if (pub) { sb_add(&s, " PUBLIC "); sb_quoted(&s, pub); sb_add(&s, " "); sb_quoted(&s, sys); }
        else if (sys) { sb_add(&s, " SYSTEM "); sb_quoted(&s, sys); }
        else { sb_add(&s, " "); sb_quoted(&s, val); }
        if (sys && nd) { sb_add(&s, " NDATA "); sb_add(&s, nd); }
        sb_add(&s, ">");
    }
    }
    return sb_take(&s);
}

/* ================================================================ NSXMLDTDNode */
static id dn_init_xml(id s, SEL c, id string) {
    (void)c;
    if (!s) return 0;
    const char *t = string ? cx_cstr(string) : 0;
    id list = MSG0(id, cls("NSMutableArray"), "array");
    size_t n = t ? strlen(t) : 0;
    const char *b = t;
    while (n && is_ws(*b)) { b++; n--; }
    const char *e = n >= 2 && b[0] == '<' && b[1] == '!' ? decl_end(b, b + n) : 0;
    if (!e || !parse_decl(b, e, list) || !MSG0(u64, list, "count")) { objc_release(s); return 0; }
    id first = MSG(id, list, "objectAtIndex:", (u64)0);
    MSG(void, cx_pb_bag(s), "addEntriesFromDictionary:", cx_pb_bag(first));    /* o primeiro nó lido */
    return s;
}
static id dn_init_kind(id s, SEL c, u64 kind, u64 opts) {
    (void)c; (void)opts;
    if (!s) return 0;
    if (kind < K_ENTITY_DECL || kind > K_NOTATION_DECL) kind = K_ENTITY_DECL;
    bput_l(s, "kind", (long)kind);
    bput_l(s, "DTDKind", kind == K_ENTITY_DECL ? D_ENT_GENERAL : kind == K_ATTR_DECL ? D_ATT_CDATA :
                         kind == K_ELEMENT_DECL ? D_EL_UNDEFINED : 0);
    return s;
}
static id dn_init(id s, SEL c) { return dn_init_kind(s, c, K_ENTITY_DECL, 0); }
static u64 dn_kind(id s, SEL c) { (void)c; return (u64)bget_l(s, "kind", K_ENTITY_DECL); }
static u64 dn_dtd_kind(id s, SEL c) { (void)c; return (u64)bget_l(s, "DTDKind", 0); }
static void dn_set_dtd_kind(id s, SEL c, u64 k) { (void)c; bput_l(s, "DTDKind", (long)k); }
static BOOL dn_external(id s, SEL c) { (void)c; return bget(s, "systemID") != 0; }
static id dn_public(id s, SEL c) { (void)c; return bget(s, "publicID"); }
static void dn_set_public(id s, SEL c, id v) { (void)c; bput_copy(s, "publicID", v); }
static id dn_system(id s, SEL c) { (void)c; return bget(s, "systemID"); }
static void dn_set_system(id s, SEL c, id v) { (void)c; bput_copy(s, "systemID", v); }
static id dn_notation(id s, SEL c) { (void)c; return bget(s, "notationName"); }
static void dn_set_notation(id s, SEL c, id v) { (void)c; bput_copy(s, "notationName", v); }

/* acessores de NSXMLNode comuns às duas classes */
static id x_name(id s, SEL c) { (void)c; return bget(s, "name"); }
static void x_set_name(id s, SEL c, id v) { (void)c; bput_copy(s, "name", v); }
static id x_local(id s, SEL c) {
    (void)c;
    const char *n = bget_c(s, "name");
    if (!n) return 0;
    const char *p = strchr(n, ':');
    return cx_str(p ? p + 1 : n);
}
static id x_prefix(id s, SEL c) {
    (void)c;
    const char *n = bget_c(s, "name"), *p = n ? strchr(n, ':') : 0;
    return p ? cx_str_n(n, (u64)(p - n)) : cx_str("");
}
static id dn_value(id s, SEL c) { (void)c; return bget(s, "value"); }
static id dn_string_value(id s, SEL c) { (void)c; id v = bget(s, "value"); return v ? v : cx_str(""); }
static void dn_set_value(id s, SEL c, id v) {
    (void)c;
    if (v && !cx_is_str(v)) v = MSG0(id, v, "description");
    bput_copy(s, "value", v);
}
static id x_parent(id s, SEL c) { (void)c; return bget_weak(s, "parent"); }
static u64 x_level(id s, SEL c) { (void)c; u64 l = 0; for (id p = bget_weak(s, "parent"); p; p = MSG0(id, p, "parent")) l++; return l; }
static u64 x_index(id s, SEL c) {
    (void)c;
    id p = bget_weak(s, "parent");
    id kids = p ? MSG0(id, p, "children") : 0;
    return kids ? MSG(u64, kids, "indexOfObjectIdenticalTo:", s) : 0;
}
static id x_root_doc(id s, SEL c) {
    (void)c;
    id p = bget_weak(s, "parent");
    return p ? MSG0(id, p, "rootDocument") : 0;
}
static id x_none(id s, SEL c) { (void)s; (void)c; return 0; }
static u64 x_zero(id s, SEL c) { (void)s; (void)c; return 0; }
static id x_none_at(id s, SEL c, u64 i) { (void)s; (void)c; (void)i; return 0; }
static id dn_xml(id s, SEL c) { (void)c; return node_xml(s); }
static id x_xml_opts(id s, SEL c, u64 o) { (void)c; (void)o; return MSG0(id, s, "XMLString"); }
static void x_detach(id s, SEL c) {
    (void)c;
    id p = bget_weak(s, "parent");
    if (!p) return;
    id kids = bget(p, "children");
    if (kids) {
        objc_retain(s);
        MSG(void, kids, "removeObjectIdenticalTo:", s);
        bput_weak(s, "parent", 0);
        objc_release(s);
    }
}
static id dn_copy(id s, SEL c, void *zone) {
    (void)c; (void)zone;
    id n = cx_alloc_instance(object_getClass(s));
    MSG(void, cx_pb_bag(n), "addEntriesFromDictionary:", cx_pb_bag(s));
    bput(n, "parent", 0);
    return n;
}

/* ================================================================ NSXMLDTD */
static id dtd_kids(id s) {
    id k = bget(s, "children");
    if (!k) { k = MSG0(id, cls("NSMutableArray"), "array"); bput(s, "children", k); }
    return k;
}
static void adopt(id dtd, id child) {
    id old = bget_weak(child, "parent");
    if (old && old != dtd) MSG0(void, child, "detach");
    bput_weak(child, "parent", dtd);
}
static id dtd_init(id s, SEL c) { (void)c; if (s) dtd_kids(s); return s; }
static id dtd_init_kind(id s, SEL c, u64 kind, u64 opts) { (void)kind; (void)opts; return dtd_init(s, c); }
static id dtd_error(const char *why) {
    id ui = MSG(id, cls("NSDictionary"), "dictionaryWithObject:forKey:", cx_str(why), cx_str("NSLocalizedDescription"));
    return MSG(id, cls("NSError"), "errorWithDomain:code:userInfo:", cx_str("NSXMLParserErrorDomain"), (long)1, ui);
}
static id dtd_init_data(id s, SEL c, id data, u64 opts, id *err) {
    (void)c; (void)opts;
    if (err) *err = 0;
    if (!s) return 0;
    const char *b = data ? MSG0(const char *, data, "bytes") : 0;
    u64 n = data ? MSG0(u64, data, "length") : 0;
    id list = MSG0(id, cls("NSMutableArray"), "array");
    if (!b || !parse_dtd(b, n, list)) {
        if (err) *err = dtd_error("DTD malformada");
        objc_release(s);
        return 0;
    }
    id kids = dtd_kids(s);
    u64 k = MSG0(u64, list, "count");
    for (u64 i = 0; i < k; i++) {
        id child = MSG(id, list, "objectAtIndex:", i);
        bput_weak(child, "parent", s);
        MSG(void, kids, "addObject:", child);
    }
    return s;
}
static id dtd_init_url(id s, SEL c, id url, u64 opts, id *err) {
    id data = url ? MSG(id, cls("NSData"), "dataWithContentsOfURL:", url) : 0;
    if (!data) {
        if (err) *err = dtd_error("não foi possível ler a DTD da URL");
        if (s) objc_release(s);
        return 0;
    }
    s = dtd_init_data(s, c, data, opts, err);
    if (s) bput_copy(s, "systemID", MSG0(id, url, "absoluteString"));
    return s;
}
static u64 dtd_kind(id s, SEL c) { (void)s; (void)c; return K_DTD; }
static id dtd_public(id s, SEL c) { (void)c; return bget(s, "publicID"); }
static void dtd_set_public(id s, SEL c, id v) { (void)c; bput_copy(s, "publicID", v); }
static id dtd_system(id s, SEL c) { (void)c; return bget(s, "systemID"); }
static void dtd_set_system(id s, SEL c, id v) { (void)c; bput_copy(s, "systemID", v); }
static id dtd_children(id s, SEL c) {
    (void)c;
    id k = bget(s, "children");
    return k && MSG0(u64, k, "count") ? MSG(id, cls("NSArray"), "arrayWithArray:", k) : 0;   /* sem filhos: nil */
}
static u64 dtd_child_count(id s, SEL c) { (void)c; id k = bget(s, "children"); return k ? MSG0(u64, k, "count") : 0; }
static id dtd_child_at(id s, SEL c, u64 i) { (void)c; id k = bget(s, "children"); return k && i < MSG0(u64, k, "count") ? MSG(id, k, "objectAtIndex:", i) : 0; }
static void dtd_insert(id s, SEL c, id child, u64 i) {
    (void)c;
    if (!child) return;
    id k = dtd_kids(s);
    u64 n = MSG0(u64, k, "count");
    objc_retain(child);
    adopt(s, child);
    MSG(void, k, "insertObject:atIndex:", child, i > n ? n : i);
    objc_release(child);
}
static void dtd_insert_many(id s, SEL c, id children, u64 i) {
    (void)c;
    u64 n = children ? MSG0(u64, children, "count") : 0;
    for (u64 j = 0; j < n; j++) { id ch = MSG(id, children, "objectAtIndex:", j); dtd_insert(s, 0, ch, i + j); }
}
static void dtd_remove_at(id s, SEL c, u64 i) {
    (void)c;
    id k = bget(s, "children");
    if (!k || i >= MSG0(u64, k, "count")) return;
    id ch = MSG(id, k, "objectAtIndex:", i);
    bput_weak(ch, "parent", 0);
    MSG(void, k, "removeObjectAtIndex:", i);
}
static void dtd_set_children(id s, SEL c, id children) {
    (void)c;
    id k = bget(s, "children");
    u64 n = k ? MSG0(u64, k, "count") : 0;
    for (u64 i = 0; i < n; i++) { id ch = MSG(id, k, "objectAtIndex:", i); bput_weak(ch, "parent", 0); }
    bput(s, "children", MSG0(id, cls("NSMutableArray"), "array"));
    dtd_insert_many(s, 0, children, 0);
}
static void dtd_add(id s, SEL c, id child) { (void)c; dtd_insert(s, 0, child, dtd_child_count(s, 0)); }
static void dtd_replace(id s, SEL c, u64 i, id node) {
    (void)c;
    if (!node || i >= dtd_child_count(s, 0)) return;
    objc_retain(node);
    dtd_remove_at(s, 0, i);
    dtd_insert(s, 0, node, i);
    objc_release(node);
}
static id dtd_find(id s, long kind, id name, id element) {
    id k = bget(s, "children");
    u64 n = k ? MSG0(u64, k, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id ch = MSG(id, k, "objectAtIndex:", i);
        if (!is_kind(ch, &NSXMLDTDNode_c) || bget_l(ch, "kind", 0) != kind) continue;
        id nm = bget(ch, "name");
        if (!nm || !name || !MSG(BOOL, nm, "isEqualToString:", name)) continue;
        if (element) { id el = bget(ch, "elementName"); if (!el || !MSG(BOOL, el, "isEqualToString:", element)) continue; }
        return ch;
    }
    return 0;
}
static id dtd_entity(id s, SEL c, id name) { (void)c; return dtd_find(s, K_ENTITY_DECL, name, 0); }
static id dtd_notation(id s, SEL c, id name) { (void)c; return dtd_find(s, K_NOTATION_DECL, name, 0); }
static id dtd_element(id s, SEL c, id name) { (void)c; return dtd_find(s, K_ELEMENT_DECL, name, 0); }
static id dtd_attribute(id s, SEL c, id name, id element) { (void)c; return element ? dtd_find(s, K_ATTR_DECL, name, element) : 0; }
static id g_predef[5];
static id dtd_predefined(id k, SEL c, id name) {
    (void)k; (void)c;
    static const char *const N[5] = {"lt", "gt", "amp", "quot", "apos"}, *const V[5] = {"<", ">", "&", "\"", "'"};
    const char *t = name ? cx_cstr(name) : 0;
    if (!t) return 0;
    for (int i = 0; i < 5; i++) {
        if (strcmp(t, N[i])) continue;
        if (!g_predef[i]) {
            id n = new_node(K_ENTITY_DECL);
            bput_c(n, "name", N[i]); bput_c(n, "value", V[i]); bput_l(n, "DTDKind", D_ENT_PREDEFINED);
            g_predef[i] = n;
        }
        return g_predef[i];
    }
    return 0;
}
static id dtd_xml(id s, SEL c) {
    (void)c;
    sb_t b = {0};
    id k = bget(s, "children");
    u64 n = k ? MSG0(u64, k, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id x = MSG0(id, MSG(id, k, "objectAtIndex:", i), "XMLString");
        if (i) sb_add(&b, "\n");
        sb_add(&b, x ? cx_cstr(x) : "");
    }
    return sb_take(&b);
}
static id dtd_string_value(id s, SEL c) { (void)s; (void)c; return cx_str(""); }

/* +[NSXMLNode DTDNodeWithXMLString:] (NSXMLNode.h), se xmldom.c ainda não tiver */
static id node_dtd_with(id k, SEL c, id string) {
    (void)k; (void)c;
    id n = MSG(id, cx_alloc_instance(&NSXMLDTDNode_c), "initWithXMLString:", string);
    return n ? objc_autorelease(n) : 0;
}

/* ================================================================ registro */
void cx_foundation_onda7_xml_init(void) {
    static int done;
    if (done++) return;
    cx_class_t *node = cx_class_named("NSXMLNode");
    if (!node) return;                                         /* xmldom.c registra antes (cx_xmldom_init) */
    static const struct { const char *sel; void *fn; } X[] = {
        {"name", (void *)x_name}, {"setName:", (void *)x_set_name}, {"localName", (void *)x_local},
        {"prefix", (void *)x_prefix}, {"parent", (void *)x_parent}, {"level", (void *)x_level},
        {"index", (void *)x_index}, {"rootDocument", (void *)x_root_doc}, {"detach", (void *)x_detach},
        {"XMLStringWithOptions:", (void *)x_xml_opts}, {"URI", (void *)x_none},
    };
    if (!cx_class_named("NSXMLDTDNode")) {
        cx_class_t *k = cx_define_class(&NSXMLDTDNode_c, &NSXMLDTDNode_m, "NSXMLDTDNode", node, 0);
        for (size_t i = 0; i < sizeof X / sizeof X[0]; i++) cx_add_method(k, X[i].sel, X[i].fn);
        static const struct { const char *sel; void *fn; } T[] = {
            {"initWithXMLString:", (void *)dn_init_xml}, {"initWithKind:options:", (void *)dn_init_kind},
            {"initWithKind:", (void *)dn_init_kind}, {"init", (void *)dn_init},
            {"kind", (void *)dn_kind}, {"DTDKind", (void *)dn_dtd_kind}, {"setDTDKind:", (void *)dn_set_dtd_kind},
            {"isExternal", (void *)dn_external}, {"publicID", (void *)dn_public}, {"setPublicID:", (void *)dn_set_public},
            {"systemID", (void *)dn_system}, {"setSystemID:", (void *)dn_set_system},
            {"notationName", (void *)dn_notation}, {"setNotationName:", (void *)dn_set_notation},
            {"stringValue", (void *)dn_string_value}, {"setStringValue:", (void *)dn_set_value},
            {"objectValue", (void *)dn_value}, {"setObjectValue:", (void *)dn_set_value},
            {"children", (void *)x_none}, {"childCount", (void *)x_zero}, {"childAtIndex:", (void *)x_none_at},
            {"XMLString", (void *)dn_xml}, {"description", (void *)dn_xml}, {"copyWithZone:", (void *)dn_copy},
        };
        for (size_t i = 0; i < sizeof T / sizeof T[0]; i++) cx_add_method(k, T[i].sel, T[i].fn);
    }
    if (!cx_class_named("NSXMLDTD")) {
        cx_class_t *k = cx_define_class(&NSXMLDTD_c, &NSXMLDTD_m, "NSXMLDTD", node, 0);
        for (size_t i = 0; i < sizeof X / sizeof X[0]; i++) cx_add_method(k, X[i].sel, X[i].fn);
        static const struct { const char *sel; void *fn; } T[] = {
            {"init", (void *)dtd_init}, {"initWithKind:options:", (void *)dtd_init_kind},
            {"initWithContentsOfURL:options:error:", (void *)dtd_init_url}, {"initWithData:options:error:", (void *)dtd_init_data},
            {"kind", (void *)dtd_kind}, {"publicID", (void *)dtd_public}, {"setPublicID:", (void *)dtd_set_public},
            {"systemID", (void *)dtd_system}, {"setSystemID:", (void *)dtd_set_system},
            {"children", (void *)dtd_children}, {"childCount", (void *)dtd_child_count}, {"childAtIndex:", (void *)dtd_child_at},
            {"insertChild:atIndex:", (void *)dtd_insert}, {"insertChildren:atIndex:", (void *)dtd_insert_many},
            {"removeChildAtIndex:", (void *)dtd_remove_at}, {"setChildren:", (void *)dtd_set_children},
            {"addChild:", (void *)dtd_add}, {"replaceChildAtIndex:withNode:", (void *)dtd_replace},
            {"entityDeclarationForName:", (void *)dtd_entity}, {"notationDeclarationForName:", (void *)dtd_notation},
            {"elementDeclarationForName:", (void *)dtd_element},
            {"attributeDeclarationForName:elementName:", (void *)dtd_attribute},
            {"XMLString", (void *)dtd_xml}, {"description", (void *)dtd_xml},
            {"stringValue", (void *)dtd_string_value}, {"objectValue", (void *)dtd_string_value},
        };
        for (size_t i = 0; i < sizeof T / sizeof T[0]; i++) cx_add_method(k, T[i].sel, T[i].fn);
        cx_add_cmethod(k, "predefinedEntityDeclarationForName:", (void *)dtd_predefined);
    }
    if (!cx_responds(node->isa, sel_registerName("DTDNodeWithXMLString:")))
        cx_add_cmethod(node, "DTDNodeWithXMLString:", (void *)node_dtd_with);
}
