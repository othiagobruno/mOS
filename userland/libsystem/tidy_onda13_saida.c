/*
 * mOS libSystem — libtidy (onda 13): limpeza e reparo (clean com classes CSS, drop-font-tags, logical-emphasis,
 * word-2000, bare, parágrafos e inline vazios, enclose-text, URIs, cores, literais, merge-divs e as opções da Apple
 * _relative/_absolute-path-base-uri, _drop-classes/ids-with-prefix e _sanitize-against-xss), o diagnóstico (doctype
 * aparente, acessibilidade, resumo) e a impressão em HTML, XHTML ou XML com indentação, quebra de linha, entidades e a
 * codificação de saída. Código original do mOS.
 */
#include "tidy_onda13.h"

#define AMP_SOLTO 0xF026u

static unsigned mod(const tdy13_no *n) { return n && n->def ? n->def->modelo : 0; }
static int id_de(const tdy13_no *n) { return n && n->def ? n->def->id : -1; }
static int e_elem(const tdy13_no *n) { return n && (n->tipo == TidyNode_Start || n->tipo == TidyNode_StartEnd); }

/* ================================================================ versões */
static unsigned aparente(tdy13_doc *d, int xhtml) {
    static const unsigned ox[] = {V_X10S, V_X10T, V_X10F, 0};
    static const unsigned o4[] = {V_H41S, V_H41T, V_H41F, V_H40S, V_H40T, V_H40F, 0};
    static const unsigned oh[] = {V_H32, V_H41S, V_H41T, V_H41F, V_H20, 0};
    const unsigned *o = xhtml ? ox : (d->doctype_dado & V_HTML4) ? o4 : oh;
    for (int i = 0; o[i]; i++) if (d->versoes & o[i]) return o[i];
    return 0;
}
static int saida_xhtml(tdy13_doc *d) {
    if (cfg(d, TidyHtmlOut)) return 0;
    return cfg(d, TidyXhtmlOut) || d->xhtml_entrada;   /* entrada XHTML sai XHTML (medido) */
}
static int saida_xml(tdy13_doc *d) { return cfg(d, TidyXmlOut) || d->xml_entrada; }
unsigned tdy13_versao_saida(tdy13_doc *d) {
    int x = saida_xhtml(d);
    switch (cfg(d, TidyDoctypeMode)) {
    case TidyDoctypeOmit: return 0;
    case TidyDoctypeStrict: return x ? V_X10S : V_H41S;
    case TidyDoctypeLoose: return x ? V_X10T : V_H41T;
    case TidyDoctypeUser: return ~0u;
    default: {
        unsigned v = aparente(d, x);
        if (!v && d->doctype_dado) v = d->doctype_dado;
        if (x && v && !(v & (V_X10S | V_X10T | V_X10F | V_X11)))
            v = (v & V_STRICT) ? V_X10S : (v & V_FRAMES) ? V_X10F : V_X10T;
        return v;
    }
    }
}

/* ================================================================ limpeza */
static tdy13_no *proximo(tdy13_no *n, tdy13_no *raiz) {        /* pré-ordem */
    if (n->filho) return n->filho;
    while (n && n != raiz) {
        if (n->prox) return n->prox;
        n = n->pai;
    }
    return 0;
}
static void troca_por_filhos(tdy13_no *n) {
    while (n->filho) {
        tdy13_no *f = n->filho;
        tdy13_no_remove(f);
        tdy13_no_insere_antes(n, f);
    }
    tdy13_no_remove(n);
    tdy13_no_libera(n);
}
static void renomeia(tdy13_doc *d, tdy13_no *n, const char *nome) {
    tdy13_free(n->nome);
    n->nome = tdy13_strdup(nome);
    n->def = tdy13_def_de(d, nome, strlen(nome));
}
static tdy13_no *head_de(tdy13_doc *d) {
    tdy13_no *h = tdy13_acha_filho(d->raiz, TidyTag_HTML);
    return h ? tdy13_acha_filho(h, TidyTag_HEAD) : 0;
}
static tdy13_no *body_de(tdy13_doc *d) {
    tdy13_no *h = tdy13_acha_filho(d->raiz, TidyTag_HTML);
    return h ? tdy13_acha_filho(h, TidyTag_BODY) : 0;
}

/* clean: estilos de apresentação viram classes num <style> do head */
typedef struct { char *estilo; char *seletor; } regra;
typedef struct { tdy13_doc *d; regra r[256]; int n, cont; } css;
static const char *classe_para(css *c, const char *elem, const char *estilo) {
    for (int i = 0; i < c->n; i++) if (!strcmp(c->r[i].estilo, estilo) && strstr(c->r[i].seletor, elem) == c->r[i].seletor) {
        const char *p = strchr(c->r[i].seletor, '.');
        return p ? p + 1 : 0;
    }
    if (c->n == 256) return 0;
    char sel[96];
    const char *pref = cfgs(c->d, TidyCSSPrefix) ? cfgs(c->d, TidyCSSPrefix) : "c";
    snprintf(sel, sizeof sel, "%s.%s%d", elem, pref, ++c->cont);
    c->r[c->n].estilo = tdy13_strdup(estilo);
    c->r[c->n].seletor = tdy13_strdup(sel);
    c->n++;
    return strchr(c->r[c->n - 1].seletor, '.') + 1;
}
static void regra_fixa(css *c, const char *sel, const char *estilo) {
    if (c->n == 256) return;
    c->r[c->n].estilo = tdy13_strdup(estilo);
    c->r[c->n].seletor = tdy13_strdup(sel);
    c->n++;
}
static void poe_classe(tdy13_no *n, const char *cls) {
    if (!cls) return;
    tdy13_attr *a = tdy13_attr_acha(n, "class");
    if (!a) { tdy13_attr_poe(n, "class", cls); return; }
    tdy13_str s = {0};
    tdy13_s_puts(&s, a->valor ? a->valor : "");
    if (s.n) tdy13_s_putc(&s, ' ');
    tdy13_s_puts(&s, cls);
    tdy13_free(a->valor);
    a->valor = s.p;
}
static void junta_estilo(tdy13_str *s, const char *prop, const char *val) {
    if (s->n) tdy13_s_puts(s, "; ");
    tdy13_s_puts(s, prop);
    tdy13_s_puts(s, ": ");
    tdy13_s_puts(s, val);
}
static const char *tamanho_fonte(const char *v) {
    /* medido no tidy do Mac: 3 é o tamanho normal (sem regra), 7 vira larger e os relativos multiplicam 1,2 */
    static const char *const t[] = {"70%", "80%", 0, "120%", "150%", "200%", "larger"};
    static const char *const mais[] = {"120%", "144%", "172%", "207%", "248%", "298%"};
    static const char *const menos[] = {"80%", "64%", "51%", "41%", "33%", "26%"};
    if (!v) return 0;
    if (*v == '+' || *v == '-') {
        int k = v[1] - '1';
        if (k < 0) return 0;
        if (k > 5) k = 5;
        return *v == '+' ? mais[k] : menos[k];
    }
    int k = *v - '1';
    return k >= 0 && k < 7 ? t[k] : 0;
}
static void limpa_estilos(tdy13_doc *d) {
    css c;
    memset(&c, 0, sizeof c);
    c.d = d;
    tdy13_no *body = body_de(d);
    if (body) {                                    /* atributos do body -> regras */
        tdy13_str s = {0};
        tdy13_attr *a;
        if ((a = tdy13_attr_acha(body, "background")) && a->valor) {
            tdy13_str u = {0};
            tdy13_s_puts(&u, "url(");
            tdy13_s_puts(&u, a->valor);
            tdy13_s_puts(&u, ")");
            junta_estilo(&s, "background-image", u.p);
            tdy13_s_free(&u);
            tdy13_attr_tira(body, a);
        }
        if ((a = tdy13_attr_acha(body, "bgcolor")) && a->valor) { junta_estilo(&s, "background-color", a->valor); tdy13_attr_tira(body, a); }
        if ((a = tdy13_attr_acha(body, "text")) && a->valor) { junta_estilo(&s, "color", a->valor); tdy13_attr_tira(body, a); }
        if (s.n) regra_fixa(&c, "body", s.p);
        tdy13_s_free(&s);
        static const char *const lk[][2] = {{"link", ":link"}, {"vlink", ":visited"}, {"alink", ":active"}};
        for (int i = 0; i < 3; i++)
            if ((a = tdy13_attr_acha(body, lk[i][0])) && a->valor) {
                char sel[24], est[96];
                snprintf(sel, sizeof sel, "a%s", lk[i][1]);
                snprintf(est, sizeof est, "color: %s", a->valor);
                regra_fixa(&c, sel, est);
                tdy13_attr_tira(body, a);
            }
    }
    for (tdy13_no *n = body, *prox; n; n = prox) {
        prox = proximo(n, body);
        if (!e_elem(n) || !n->def) continue;
        int id = n->def->id;
        tdy13_str s = {0};
        tdy13_attr *a;
        if (id == TidyTag_FONT) {
            for (a = n->attrs; a; a = a->prox) {
                if (!a->valor) continue;
                if (!tdy13_casecmp(a->nome, "face")) junta_estilo(&s, "font-family", a->valor);
                else if (!tdy13_casecmp(a->nome, "size") && tamanho_fonte(a->valor)) junta_estilo(&s, "font-size", tamanho_fonte(a->valor));
                else if (!tdy13_casecmp(a->nome, "color")) junta_estilo(&s, "color", a->valor);
            }
            tdy13_no *pai = n->pai;
            if (s.n && pai && pai != body && pai->filho == n && pai->ultimo == n && pai->def
                && (pai->def->modelo & M_BLOCO) && !tdy13_attr_acha(pai, "class") && !tdy13_attr_acha(pai, "style")) {
                /* <p><font ...>x</font></p>: o estilo vai para o p e o font some */
                poe_classe(pai, classe_para(&c, pai->nome, s.p));
                tdy13_s_free(&s);
                tdy13_no *f = n->filho;
                troca_por_filhos(n);
                prox = f ? f : proximo(pai, body);
                continue;
            }
            while ((a = tdy13_attr_acha(n, "face"))) tdy13_attr_tira(n, a);
            while ((a = tdy13_attr_acha(n, "size"))) tdy13_attr_tira(n, a);
            while ((a = tdy13_attr_acha(n, "color"))) tdy13_attr_tira(n, a);
            renomeia(d, n, "span");
            if (s.n) poe_classe(n, classe_para(&c, "span", s.p));
            else if (!n->attrs) { prox = n->filho ? n->filho : proximo(n, body); if (n->filho) { tdy13_no *f = n->filho; troca_por_filhos(n); prox = f; } else { prox = proximo(n, body); } }
        } else if (id == TidyTag_CENTER) {
            renomeia(d, n, "div");
            poe_classe(n, classe_para(&c, "div", "text-align: center"));
        } else if (id == TidyTag_U || id == TidyTag_S || id == TidyTag_STRIKE) {
            renomeia(d, n, "span");
            poe_classe(n, classe_para(&c, "span", id == TidyTag_U ? "text-decoration: underline" : "text-decoration: line-through"));
        } else if ((id == TidyTag_P || id == TidyTag_DIV || (mod(n) & M_TITULO) || id == TidyTag_TD || id == TidyTag_TH)
                   && (a = tdy13_attr_acha(n, "align")) && a->valor) {
            char est[64];
            snprintf(est, sizeof est, "text-align: %s", a->valor);
            for (char *p = est; *p; p++) *p = (char)tolower((unsigned char)*p);
            tdy13_attr_tira(n, a);
            poe_classe(n, classe_para(&c, n->nome, est));
        }
        tdy13_s_free(&s);
    }
    if (!c.n) return;
    tdy13_no *head = head_de(d);
    if (!head) goto fim;
    {
        tdy13_no *st = tdy13_no_elem(d, "style");
        tdy13_attr_poe(st, "type", "text/css");
        tdy13_str t = {0};
        for (int i = c.n - 1; i >= 0; i--) {        /* o tidy lista da mais nova para a mais velha */
            tdy13_s_puts(&t, "\n ");
            tdy13_s_puts(&t, c.r[i].seletor);
            tdy13_s_puts(&t, " {");
            tdy13_s_puts(&t, c.r[i].estilo);
            tdy13_s_puts(&t, "}");
        }
        tdy13_s_puts(&t, "\n");
        tdy13_no *x = tdy13_no_novo(TidyNode_Text);
        x->texto = t.p;
        x->ntexto = t.n;
        tdy13_no_anexa(st, x);
        tdy13_no_anexa(head, st);
    }
fim:
    for (int i = 0; i < c.n; i++) { tdy13_free(c.r[i].estilo); tdy13_free(c.r[i].seletor); }
}

static int vazio_de_conteudo(tdy13_no *n) {
    for (tdy13_no *f = n->filho; f; f = f->prox) {
        if (f->tipo == TidyNode_Text) { for (size_t k = 0; k < f->ntexto; k++) if (f->texto[k] != ' ') return 0; continue; }
        if (f->tipo == TidyNode_Comment) continue;
        return 0;
    }
    return 1;
}
static int podavel(tdy13_doc *d, tdy13_no *f) {
    if (!f->def || !vazio_de_conteudo(f)) return 0;
    unsigned m = f->def->modelo;
    int id = f->def->id;
    if (m & (M_VAZIA | M_TABELA | M_GRUPO | M_LINHA | M_CELULA | M_HTML | M_CABECA | M_QUADROS | M_OBJETO | M_CRU)) return 0;
    if ((m & M_NOVA) || id == TidyTag_TEXTAREA || id == TidyTag_TITLE || id == TidyTag_IFRAME || id == TidyTag_BODY
        || id == TidyTag_HEAD || id == TidyTag_OPTION || id == TidyTag_LABEL) return 0;
    if (tdy13_attr_acha(f, "id") || tdy13_attr_acha(f, "name")) return 0;
    if (f->attrs && ((m & M_BLOCO) || id == TidyTag_A)) return 0;
    if (id == TidyTag_P && !cfg(d, TidyDropEmptyParas)) return 0;
    return 1;
}
static int poda_vazios(tdy13_doc *d, tdy13_no *p) {
    int mexeu = 0;
    for (tdy13_no *f = p->filho, *prox; f; f = prox) {
        prox = f->prox;
        if (f->tipo != TidyNode_Start) continue;
        mexeu |= poda_vazios(d, f);
        if (!podavel(d, f)) continue;
        tdy13_relata(d, TidyWarning, f->linha, f->coluna, "trimming empty <%s>", f->nome);
        tdy13_no_remove(f);
        tdy13_no_libera(f);
        mexeu = 1;
    }
    return mexeu;
}
static void palavra_2000(tdy13_doc *d, tdy13_no *raiz) {
    for (tdy13_no *n = raiz, *prox; n; n = prox) {
        prox = proximo(n, raiz);
        if ((n->tipo == TidyNode_Section) || (n->tipo == TidyNode_Comment && n->texto && !strncmp(n->texto, "[if", 3))) {
            prox = n->prox ? n->prox : proximo(n->pai, raiz);
            tdy13_no *pai = n->pai;
            tdy13_no_remove(n);
            tdy13_no_libera(n);
            if (!prox && pai) prox = 0;
            continue;
        }
        if (!e_elem(n)) continue;
        if (n->nome && strchr(n->nome, ':')) {           /* o:p, w:..., v:... */
            tdy13_no *f = n->filho;
            tdy13_no *dep = n->prox;
            tdy13_no *pai = n->pai;
            troca_por_filhos(n);
            prox = f ? f : dep ? dep : proximo(pai, raiz);
            continue;
        }
        for (tdy13_attr *a = n->attrs, *pa; a; a = pa) {
            pa = a->prox;
            if (!tdy13_casecmp(a->nome, "class") && a->valor && !tdy13_ncasecmp(a->valor, "Mso", 3)) tdy13_attr_tira(n, a);
            else if (!tdy13_casecmp(a->nome, "lang") && n->def && n->def->id != TidyTag_HTML) tdy13_attr_tira(n, a);
            else if (!tdy13_casecmp(a->nome, "style") && a->valor && strstr(a->valor, "mso-")) {
                /* tira só as propriedades mso-* */
                tdy13_str s = {0};
                for (char *p = a->valor; *p;) {
                    char *q = strchr(p, ';');
                    size_t k = q ? (size_t)(q - p) : strlen(p);
                    char *x = p;
                    while (*x == ' ' && x < p + k) x++;
                    if (strncmp(x, "mso-", 4) && x < p + k) {
                        if (s.n) tdy13_s_puts(&s, "; ");
                        tdy13_s_put(&s, x, (size_t)(p + k - x));
                    }
                    p += k;
                    if (*p == ';') p++;
                }
                if (s.n) { tdy13_free(a->valor); a->valor = s.p; }
                else { tdy13_s_free(&s); tdy13_attr_tira(n, a); }
            } else if (!strncmp(a->nome, "xmlns:", 6)) tdy13_attr_tira(n, a);
        }
    }
}
static void troca_texto(tdy13_no *raiz, unsigned de, const char *para) {
    for (tdy13_no *n = raiz; n; n = proximo(n, raiz)) {
        if (n->tipo != TidyNode_Text || (n->pai && (mod(n->pai) & (M_CRU)))) continue;
        tdy13_str s = {0};
        int mudou = 0;
        for (size_t k = 0; k < n->ntexto;) {
            unsigned cp;
            int m = tdy13_utf8_dec(n->texto + k, n->ntexto - k, &cp);
            if (cp == de) { tdy13_s_puts(&s, para); mudou = 1; }
            else tdy13_s_put(&s, n->texto + k, (size_t)m);
            k += (size_t)m;
        }
        if (mudou) { tdy13_free(n->texto); n->texto = s.p ? s.p : tdy13_strdup(""); n->ntexto = s.n; }
        else tdy13_s_free(&s);
    }
}
static int texto_ou_inline(tdy13_no *n) {
    if (n->tipo == TidyNode_Text) return 1;
    if (!e_elem(n) || !n->def) return 0;
    unsigned m = n->def->modelo;
    return (m & M_INLINE) && !(m & M_BLOCO);
}
static void envolve_texto(tdy13_doc *d, tdy13_no *bloco) {
    for (tdy13_no *f = bloco->filho; f;) {
        if (!texto_ou_inline(f) || (f->tipo == TidyNode_Text && !f->ntexto)) { f = f->prox; continue; }
        tdy13_no *p = tdy13_no_elem(d, "p");
        tdy13_no_insere_antes(f, p);
        while (f && texto_ou_inline(f)) {
            tdy13_no *prox = f->prox;
            tdy13_no_remove(f);
            tdy13_no_anexa(p, f);
            f = prox;
        }
    }
}
static int url_relativo(const char *u) {
    if (!u || !*u || *u == '#') return 0;
    for (const char *p = u; *p && *p != '/' && *p != '?' && *p != '#'; p++) if (*p == ':') return 0;
    return !(u[0] == '/' && u[1] == '/');
}
static void limpa_uri(tdy13_doc *d, tdy13_no *n, tdy13_attr *a) {
    if (!a->valor) return;
    if (cfg(d, TidyFixBackslash)) for (char *p = a->valor; *p; p++) if (*p == '\\') *p = '/';
    const char *rel = cfgs(d, TidyRelativePathBaseUri), *abs_ = cfgs(d, TidyAbsolutePathBaseUri);
    if (url_relativo(a->valor) && (rel || abs_)) {
        const char *base = a->valor[0] == '/' ? abs_ : rel;
        if (base) {
            tdy13_str s = {0};
            tdy13_s_puts(&s, base);
            const char *v = a->valor;
            if (s.n && s.p[s.n - 1] == '/' && *v == '/') v++;
            tdy13_s_puts(&s, v);
            tdy13_free(a->valor);
            a->valor = s.p;
        }
    }
    if (cfg(d, TidyFixUri)) {
        tdy13_str s = {0};
        int mudou = 0;
        for (const unsigned char *p = (const unsigned char *)a->valor; *p; p++) {
            if (*p > 127 || *p == ' ') {
                char h[4];
                snprintf(h, sizeof h, "%%%02X", *p);
                tdy13_s_puts(&s, h);
                mudou = 1;
            } else tdy13_s_putc(&s, *p);
        }
        if (mudou) {
            tdy13_relata(d, TidyWarning, n->linha, n->coluna, "<%s> escaping malformed URI reference", n->nome);
            tdy13_free(a->valor);
            a->valor = s.p;
        } else tdy13_s_free(&s);
    }
}
static const char *nome_cor(const char *v) {
    static const char *const t[][2] = {{"#000000", "black"}, {"#C0C0C0", "silver"}, {"#808080", "gray"},
        {"#FFFFFF", "white"}, {"#800000", "maroon"}, {"#FF0000", "red"}, {"#800080", "purple"}, {"#FF00FF", "fuchsia"},
        {"#008000", "green"}, {"#00FF00", "lime"}, {"#808000", "olive"}, {"#FFFF00", "yellow"}, {"#000080", "navy"},
        {"#0000FF", "blue"}, {"#008080", "teal"}, {"#00FFFF", "aqua"}};
    for (int i = 0; i < 16; i++) if (!tdy13_casecmp(v, t[i][0])) return t[i][1];
    return 0;
}
static int literal_enumerado(const char *nome) {
    static const char *const t[] = {"align", "valign", "method", "shape", "clear", "dir", "scope", "frame", "rules",
                                    "scrolling", "valuetype", "nowrap", "checked", "selected", "disabled", "readonly",
                                    "multiple", "compact", "noshade", "declare", "defer", "ismap", "nohref", 0};
    for (int i = 0; t[i]; i++) if (!tdy13_casecmp(nome, t[i])) return 1;
    return 0;
}
static int tem_prefixo_lista(const char *v, const char *pref) {
    return pref && *pref && v && !strncmp(v, pref, strlen(pref));
}
static void atributos(tdy13_doc *d, tdy13_no *raiz) {
    int xss = cfg(d, TidySanitizeAgainstXSS) != 0;
    for (tdy13_no *n = raiz, *prox; n; n = prox) {
        prox = proximo(n, raiz);
        if (!e_elem(n)) continue;
        if (xss && n->def && (n->def->id == TidyTag_SCRIPT || n->def->id == TidyTag_OBJECT || n->def->id == TidyTag_EMBED
                              || n->def->id == TidyTag_APPLET || n->def->id == TidyTag_IFRAME)) {
            prox = n->prox ? n->prox : proximo(n->pai, raiz);
            for (tdy13_no *p = n->pai; prox == 0 && p && p != raiz; p = p->pai) if (p->prox) { prox = p->prox; break; }
            tdy13_no_remove(n);
            tdy13_no_libera(n);
            continue;
        }
        for (tdy13_attr *a = n->attrs, *pa; a; a = pa) {
            pa = a->prox;
            if (cfg(d, TidyDropPropAttrs) && (!a->def || (a->def->versoes & V_PROP))
                && strncmp(a->nome, "xml", 3)) { tdy13_attr_tira(n, a); continue; }
            if (xss && ((a->def && a->def->evento) || !tdy13_ncasecmp(a->nome, "on", 2))) { tdy13_attr_tira(n, a); continue; }
            if (xss && a->valor && a->def && a->def->url) {
                const char *v = a->valor;
                while (*v == ' ') v++;
                if (!tdy13_ncasecmp(v, "javascript:", 11) || !tdy13_ncasecmp(v, "vbscript:", 9)) { tdy13_attr_tira(n, a); continue; }
            }
            if (!tdy13_casecmp(a->nome, "id") && tem_prefixo_lista(a->valor, cfgs(d, TidyDropIdsWithPrefix))) {
                tdy13_attr_tira(n, a);
                continue;
            }
            if (!tdy13_casecmp(a->nome, "class") && a->valor && cfgs(d, TidyDropClassesWithPrefix)) {
                tdy13_str s = {0};
                for (char *p = a->valor; *p;) {
                    while (*p == ' ') p++;
                    char *q = p;
                    while (*q && *q != ' ') q++;
                    if (q > p && strncmp(p, cfgs(d, TidyDropClassesWithPrefix), strlen(cfgs(d, TidyDropClassesWithPrefix)))) {
                        if (s.n) tdy13_s_putc(&s, ' ');
                        tdy13_s_put(&s, p, (size_t)(q - p));
                    }
                    p = q;
                }
                if (s.n) { tdy13_free(a->valor); a->valor = s.p; }
                else { tdy13_s_free(&s); tdy13_attr_tira(n, a); }
                continue;
            }
            if (a->def && a->def->url) limpa_uri(d, n, a);
            if (cfg(d, TidyReplaceColor) && a->valor && a->def
                && (a->def->id == TidyAttr_BGCOLOR || a->def->id == TidyAttr_COLOR || a->def->id == TidyAttr_TEXT
                    || a->def->id == TidyAttr_LINK || a->def->id == TidyAttr_VLINK || a->def->id == TidyAttr_ALINK)) {
                const char *c = nome_cor(a->valor);
                if (c) { tdy13_free(a->valor); a->valor = tdy13_strdup(c); }
            }
            if (cfg(d, TidyLowerLiterals) && a->valor && literal_enumerado(a->nome))
                for (char *p = a->valor; *p; p++) *p = (char)tolower((unsigned char)*p);
        }
    }
}
static void junta_divs(tdy13_doc *d, tdy13_no *raiz) {
    for (tdy13_no *n = raiz; n; n = proximo(n, raiz)) {
        while (tdy13_e(n, TidyTag_DIV) && n->filho && n->filho == n->ultimo && tdy13_e(n->filho, TidyTag_DIV)) {
            tdy13_no *f = n->filho;
            for (tdy13_attr *a = f->attrs; a; a = a->prox) {
                tdy13_attr *b = tdy13_attr_acha(n, a->nome);
                if (b && a->valor && (!tdy13_casecmp(a->nome, "style") || !tdy13_casecmp(a->nome, "class"))) {
                    tdy13_str s = {0};
                    tdy13_s_puts(&s, b->valor ? b->valor : "");
                    tdy13_s_puts(&s, !tdy13_casecmp(a->nome, "style") ? "; " : " ");
                    tdy13_s_puts(&s, a->valor);
                    tdy13_free(b->valor);
                    b->valor = s.p;
                } else tdy13_attr_poe(n, a->nome, a->valor);
            }
            tdy13_no_remove(f);
            while (f->filho) { tdy13_no *g = f->filho; tdy13_no_remove(g); tdy13_no_anexa(n, g); }
            tdy13_no_libera(f);
        }
    }
    (void)d;
}

static void meta_gerador(tdy13_doc *d);
int tdy13_limpa(tdy13_doc *d) {
    if (!d->raiz) return tdy13_status(d);
    if (d->limpo) return tdy13_status(d);
    d->limpo = 1;
    if (d->xml_entrada) return tdy13_status(d);
    tdy13_no *raiz = d->raiz;
    if (cfg(d, TidyWord2000) || cfg(d, TidyMakeBare)) palavra_2000(d, raiz);
    /* o meta generator entra na árvore na limpeza, como no tidy (sem acessibilidade) */
    if (cfg(d, TidyMark) && !cfg(d, TidyAccessibilityCheckLevel)) meta_gerador(d);
    if (cfg(d, TidyDropFontTags)) {
        for (tdy13_no *n = raiz, *prox; n; n = prox) {
            prox = proximo(n, raiz);
            int centro = tdy13_e(n, TidyTag_CENTER);
            if (tdy13_e(n, TidyTag_FONT) || (centro && !cfg(d, TidyMakeClean))) {
                tdy13_no *f = n->filho, *dep = n->prox, *pai = n->pai;
                if (centro && dep) tdy13_no_insere_antes(dep, tdy13_no_elem(d, "br"));  /* a quebra que o center dava */
                troca_por_filhos(n);
                prox = f ? f : dep ? dep : proximo(pai, raiz);
                continue;
            }
            /* sem clean, o align dos blocos vira estilo no próprio elemento */
            tdy13_attr *al;
            if (!cfg(d, TidyMakeClean) && e_elem(n) && n->def && (n->def->modelo & M_BLOCO)
                && (al = tdy13_attr_acha(n, "align")) && al->valor) {
                char est[64];
                snprintf(est, sizeof est, "text-align: %s", al->valor);
                for (char *q = est; *q; q++) *q = (char)tolower((unsigned char)*q);
                tdy13_attr_tira(n, al);
                tdy13_attr *st = tdy13_attr_acha(n, "style");
                if (st && st->valor && *st->valor) {
                    tdy13_str x = {0};
                    tdy13_s_puts(&x, est);
                    tdy13_s_puts(&x, "; ");
                    tdy13_s_puts(&x, st->valor);
                    tdy13_free(st->valor);
                    st->valor = x.p;
                } else tdy13_attr_poe(n, "style", est);
            }
        }
    }
    if (cfg(d, TidyMakeClean)) limpa_estilos(d);
    if (cfg(d, TidyLogicalEmphasis))
        for (tdy13_no *n = raiz; n; n = proximo(n, raiz)) {
            if (tdy13_e(n, TidyTag_I)) renomeia(d, n, "em");
            else if (tdy13_e(n, TidyTag_B)) renomeia(d, n, "strong");
        }
    atributos(d, raiz);
    while (poda_vazios(d, raiz)) {}
    tdy13_no *body = body_de(d);
    if (body && cfg(d, TidyEncloseBodyText)) envolve_texto(d, body);
    if (body && cfg(d, TidyEncloseBlockText))
        for (tdy13_no *n = body; n; n = proximo(n, body))
            if (e_elem(n) && n->def && (n->def->id == TidyTag_BODY || n->def->id == TidyTag_BLOCKQUOTE || n->def->id == TidyTag_DIV
                                                     || n->def->id == TidyTag_FORM || n->def->id == TidyTag_NOSCRIPT
                                                     || n->def->id == TidyTag_CENTER || n->def->id == TidyTag_DD
                                                     || n->def->id == TidyTag_LI || n->def->id == TidyTag_TD
                                                     || n->def->id == TidyTag_TH)) {
                int tem_bloco = 0;
                for (tdy13_no *f = n->filho; f; f = f->prox) if (e_elem(f) && !texto_ou_inline(f)) tem_bloco = 1;
                if (tem_bloco || n->def->id == TidyTag_BLOCKQUOTE || n->def->id == TidyTag_FORM || n == body) envolve_texto(d, n);
            }
    if (cfg(d, TidyMakeBare) || cfg(d, TidyAsciiChars)) {
        troca_texto(raiz, 0x2018, "'");
        troca_texto(raiz, 0x2019, "'");
        troca_texto(raiz, 0x201C, "\"");
        troca_texto(raiz, 0x201D, "\"");
        troca_texto(raiz, 0x2013, "-");
        troca_texto(raiz, 0x2014, "--");
        troca_texto(raiz, 0x2026, "...");
    }
    if (cfg(d, TidyMakeClean) && cfg(d, TidyMergeDivs)) junta_divs(d, raiz);
    if (saida_xhtml(d) && !cfg(d, TidyXmlOut)) {
        tdy13_no *h = tdy13_acha_filho(raiz, TidyTag_HTML);
        if (h && !tdy13_attr_acha(h, "xmlns")) tdy13_attr_poe(h, "xmlns", "http://www.w3.org/1999/xhtml");
    }
    if (cfg(d, TidyEscapeCdata))
        for (tdy13_no *n = raiz; n; n = proximo(n, raiz)) if (n->tipo == TidyNode_CDATA) n->tipo = TidyNode_Text;
    return tdy13_status(d);
}

/* ================================================================ diagnóstico */
static void acesso(tdy13_doc *d, tdy13_no *raiz, int nivel) {
    tdy13_no *html = tdy13_acha_filho(raiz, TidyTag_HTML);
    for (tdy13_no *n = raiz; n; n = proximo(n, raiz)) {
        if (!e_elem(n) || !n->def) continue;
        int id = n->def->id;
        if (id == TidyTag_IMG) {
            tdy13_relata(d, TidyAccess, n->linha, n->coluna, "[2.1.1.1]: ensure information not conveyed through color alone (image).");
            if (!tdy13_attr_acha(n, "alt"))
                tdy13_relata(d, TidyAccess, n->linha, n->coluna, "[1.1.1.1]: <img> missing 'alt' text.");
            if (!tdy13_attr_acha(n, "longdesc"))
                tdy13_relata(d, TidyAccess, n->linha, n->coluna, "[1.1.2.1]: <img> missing 'longdesc' and d-link.");
        }
        if (id == TidyTag_AREA && !tdy13_attr_acha(n, "alt"))
            tdy13_relata(d, TidyAccess, n->linha, n->coluna, "[1.1.2.1]: <area> missing 'alt' text.");
        if (id == TidyTag_INPUT) {
            tdy13_attr *t = tdy13_attr_acha(n, "type");
            if (t && t->valor && !tdy13_casecmp(t->valor, "image") && !tdy13_attr_acha(n, "alt"))
                tdy13_relata(d, TidyAccess, n->linha, n->coluna, "[1.1.3.1]: <input type=\"image\"> missing 'alt' text.");
        }
        if (id == TidyTag_APPLET && !tdy13_attr_acha(n, "alt"))
            tdy13_relata(d, TidyAccess, n->linha, n->coluna, "[1.1.4.1]: <applet> missing 'alt' text.");
        if ((id == TidyTag_FRAME || id == TidyTag_IFRAME) && !tdy13_attr_acha(n, "title"))
            tdy13_relata(d, TidyAccess, n->linha, n->coluna, "[12.1.1.1]: <%s> missing 'title'.", n->nome);
        if (nivel >= 2 && id == TidyTag_TABLE && !tdy13_attr_acha(n, "summary"))
            tdy13_relata(d, TidyAccess, n->linha, n->coluna, "[5.5.1.1]: <table> missing summary.");
        if (nivel >= 2 && (id == TidyTag_BLINK || id == TidyTag_MARQUEE))
            tdy13_relata(d, TidyAccess, n->linha, n->coluna, "[7.2.1.1]: remove <%s>.", n->nome);
    }
    if (nivel >= 3 && html && !tdy13_attr_acha(html, "lang") && !tdy13_attr_acha(html, "xml:lang"))
        tdy13_relata(d, TidyAccess, html->linha, html->coluna, "[4.3.1.1]: language not identified.");
}
int tdy13_diagnostica(tdy13_doc *d) {
    if (!d->raiz) return tdy13_status(d);
    if (cfg(d, TidyAccessibilityCheckLevel) && !d->diagnosticado) {
        tdy13_msg(d, "\nAccessibility Checks: Version 0.1\n\n");
        acesso(d, d->raiz, (int)cfg(d, TidyAccessibilityCheckLevel));
    }
    d->diagnosticado = 1;
    if (!cfg(d, TidyQuiet)) {
        if (d->fpi_dado) tdy13_relata(d, TidyInfo, 0, 0, "Doctype given is \"%s\"", d->fpi_dado);
        if (!d->xml_entrada) {
            unsigned v = aparente(d, d->xhtml_entrada || saida_xhtml(d) || cfg(d, TidyXmlOut));
            const tdy13_doctype *dt = tdy13_doctype_vers(v);
            tdy13_relata(d, TidyInfo, 0, 0, "Document content looks like %s", dt ? dt->nome : "HTML Proprietary");
            if (!saida_xhtml(d) && !saida_xml(d)) {
                unsigned vs = tdy13_versao_saida(d);
                const tdy13_doctype *ds = vs && vs != ~0u ? tdy13_doctype_vers(vs) : 0;
                if (ds && ds->si && !d->fpi_dado) tdy13_relata(d, TidyInfo, 0, 0, "No system identifier in emitted doctype");
            }
        }
        if (d->erros || d->avisos) {           /* medido: o resumo não conta os avisos de acessibilidade */
            const char *oc = d->ocultos ? " Not all warnings/errors were shown." : "";
            tdy13_msg(d, "%u %s, %u %s were found!%s\n\n", d->avisos, d->avisos == 1 ? "warning" : "warnings", d->erros,
                          d->erros == 1 ? "error" : "errors", oc);
        } else tdy13_msg(d, "No warnings or errors were found.\n\n");
        if (d->erros)
            tdy13_msg(d, "This document has errors that must be fixed before\n"
                         "using HTML Tidy to generate a tidied up version.\n\n");
    }
    return tdy13_status(d);
}

/* ================================================================ impressão */
typedef struct {
    tdy13_doc *d;
    TidyOutputSink *s;
    TidyBuffer *buf;            /* alternativa ao sink (tidyNodeGetText) */
    int enc, xhtml, xml, maiusc_tag, maiusc_attr, esconde_fim;
    uint wrap, passo, ind;
    int modo_ind;               /* TidyNoState / Yes / Auto */
    tdy13_str linha;            /* linha corrente, em UTF-8 */
    uint col;
    size_t quebra;              /* posição da última quebra possível (0 = nenhuma) */
    int quebra_consome;         /* a quebra engole o espaço da posição */
    uint col_quebra;
    int em_pre;
    unsigned linhas;            /* linhas já terminadas (para a linha em branco do modo indent) */
    tdy13_no *ult_simples;      /* último elemento vazio que coube numa linha só */
    tdy13_no *ult_multi;        /* último elemento vazio que quebrou em mais de uma linha */
    int nao_apara;              /* não tira o espaço do fim da linha (doctype) */
} imp;

static void byte_saida(imp *p, unsigned char b) {
    if (p->buf) tidyBufPutByte(p->buf, b);
    else p->s->putByte(p->s->sinkData, b);
}
static int inversa(const unsigned short *t, int n, unsigned cp) {
    for (int i = 0; i < n; i++) if (t[i] == cp) return i;
    return -1;
}
static void cp_saida(imp *p, unsigned cp) {
    int k;
    switch (p->enc) {
    case E_UTF8: {
        tdy13_str s = {0};
        tdy13_s_utf8(&s, cp);
        for (size_t i = 0; i < s.n; i++) byte_saida(p, (unsigned char)s.p[i]);
        tdy13_s_free(&s);
        return;
    }
    case E_UTF16LE: case E_UTF16BE: case E_UTF16: {
        unsigned u[2];
        int n = 1;
        if (cp >= 0x10000) { cp -= 0x10000; u[0] = 0xD800 + (cp >> 10); u[1] = 0xDC00 + (cp & 0x3FF); n = 2; }
        else u[0] = cp;
        for (int i = 0; i < n; i++) {
            if (p->enc == E_UTF16LE) { byte_saida(p, (unsigned char)(u[i] & 255)); byte_saida(p, (unsigned char)(u[i] >> 8)); }
            else { byte_saida(p, (unsigned char)(u[i] >> 8)); byte_saida(p, (unsigned char)(u[i] & 255)); }
        }
        return;
    }
    case E_MAC: if (cp < 128) byte_saida(p, (unsigned char)cp); else if ((k = inversa(tdy13_macroman, 128, cp)) >= 0) byte_saida(p, (unsigned char)(0x80 + k)); return;
    case E_IBM858: if (cp < 128) byte_saida(p, (unsigned char)cp); else if ((k = inversa(tdy13_ibm858, 128, cp)) >= 0) byte_saida(p, (unsigned char)(0x80 + k)); return;
    case E_WIN1252: if (cp < 0x80 || (cp >= 0xA0 && cp < 0x100)) byte_saida(p, (unsigned char)cp); else if ((k = inversa(tdy13_win1252, 32, cp)) >= 0) byte_saida(p, (unsigned char)(0x80 + k)); return;
    case E_LATIN0: if (cp < 0xA0) byte_saida(p, (unsigned char)cp); else if ((k = inversa(tdy13_latin0, 96, cp)) >= 0) byte_saida(p, (unsigned char)(0xA0 + k)); return;
    default: byte_saida(p, (unsigned char)(cp & 255)); return;
    }
}
static int representa(imp *p, unsigned cp) {
    switch (p->enc) {
    case E_ASCII: return cp < 128;
    case E_LATIN1: return cp < 256;
    case E_LATIN0: return cp < 0xA0 || inversa(tdy13_latin0, 96, cp) >= 0;
    case E_MAC: case E_WIN1252: case E_IBM858: return cp < 128;   /* medido: o tidy do Mac sai com entidades */
    case E_UTF8: case E_UTF16: case E_UTF16LE: case E_UTF16BE: return 1;
    default: return cp < 256;
    }
}
static void fim_de_linha(imp *p) {
    ulong nl = cfg(p->d, TidyNewline);
    if (nl == TidyCRLF) { cp_saida(p, '\r'); cp_saida(p, '\n'); }
    else cp_saida(p, nl == TidyCR ? '\r' : '\n');
}
static void despeja_linha(imp *p, size_t ate) {
    size_t k = ate;
    if (!p->em_pre && !p->nao_apara) while (k && p->linha.p[k - 1] == ' ') k--;
    for (size_t i = 0; i < k;) {
        unsigned cp;
        int m = tdy13_utf8_dec(p->linha.p + i, k - i, &cp);
        cp_saida(p, cp);
        i += (size_t)m;
    }
}
static void nova_linha(imp *p) {
    despeja_linha(p, p->linha.n);
    fim_de_linha(p);
    p->linha.n = 0;
    if (p->linha.p) p->linha.p[0] = 0;
    p->col = 0;
    p->quebra = 0;
    p->linhas++;
}
static void garante_linha(imp *p) { if (p->col) nova_linha(p); }
static void indenta(imp *p) {
    if (p->col) return;
    for (uint i = 0; i < p->ind; i++) tdy13_s_putc(&p->linha, ' ');
    p->col = p->ind;
}
static void quebra_se_preciso(imp *p) {
    if (!p->wrap || p->em_pre || p->col < p->wrap || !p->quebra) return;
    size_t q = p->quebra;
    tdy13_str resto = {0};
    size_t ini = q + (p->quebra_consome ? 1 : 0);
    if (ini < p->linha.n) tdy13_s_put(&resto, p->linha.p + ini, p->linha.n - ini);
    despeja_linha(p, q);
    fim_de_linha(p);
    p->linhas++;
    p->linha.n = 0;
    p->col = 0;
    p->quebra = 0;
    indenta(p);
    for (size_t i = 0; i < resto.n;) {
        unsigned cp;
        int m = tdy13_utf8_dec(resto.p + i, resto.n - i, &cp);
        tdy13_s_put(&p->linha, resto.p + i, (size_t)m);
        p->col++;
        i += (size_t)m;
    }
    tdy13_s_free(&resto);
}
static void put_cp(imp *p, unsigned cp) {
    indenta(p);
    tdy13_s_utf8(&p->linha, cp);
    p->col++;
    quebra_se_preciso(p);
}
static void put_s(imp *p, const char *s) {
    indenta(p);
    for (size_t i = 0, n = strlen(s); i < n;) {
        unsigned cp;
        int m = tdy13_utf8_dec(s + i, n - i, &cp);
        tdy13_s_put(&p->linha, s + i, (size_t)m);
        p->col++;
        i += (size_t)m;
    }
    quebra_se_preciso(p);
}
static void marca_quebra(imp *p, int consome) {
    if (p->em_pre) return;
    indenta(p);
    if (p->linha.n <= p->ind) return;
    p->quebra = p->linha.n;
    p->quebra_consome = consome;
}
static void espaco_quebravel(imp *p) {
    indenta(p);
    if (p->linha.n && p->linha.p[p->linha.n - 1] == ' ') return;
    marca_quebra(p, 1);
    tdy13_s_putc(&p->linha, ' ');
    p->col++;
    quebra_se_preciso(p);
}

/* caractere de conteúdo com as entidades que a saída pede */
static void put_char_texto(imp *p, unsigned cp, int em_attr) {
    tdy13_doc *d = p->d;
    char e[16];
    const char *nome;
    if (cp == '<') { put_s(p, "&lt;"); return; }
    if (cp == '>' && !em_attr) { put_s(p, "&gt;"); return; }
    if (cp == '&') { put_s(p, "&amp;"); return; }
    if (cp == AMP_SOLTO) { put_s(p, cfg(d, TidyQuoteAmpersand) ? "&amp;" : "&"); return; }
    if (cp == '"' && (em_attr || cfg(d, TidyQuoteMarks))) { put_s(p, "&quot;"); return; }
    if (cp == 0xA0 && cfg(d, TidyQuoteNbsp)) { put_s(p, cfg(d, TidyNumEntities) || p->xml ? "&#160;" : "&nbsp;"); return; }
    if (cp < 128 || (representa(p, cp) && cp != 0xA0)) { put_cp(p, cp); return; }
    if (cp == 0xA0 && representa(p, cp)) { put_cp(p, cp); return; }
    if (!cfg(d, TidyNumEntities) && !(p->xml && !p->xhtml) && (nome = tdy13_entidade_nome(cp))) {
        snprintf(e, sizeof e, "&%s;", nome);
        put_s(p, e);
        return;
    }
    snprintf(e, sizeof e, "&#%u;", cp);
    put_s(p, e);
}
static void put_texto(imp *p, const char *t, size_t n, int pre) {
    for (size_t i = 0; i < n;) {
        unsigned cp;
        int m = tdy13_utf8_dec(t + i, n - i, &cp);
        i += (size_t)m;
        if (pre) {
            if (cp == '\n') { nova_linha(p); continue; }
            if (cp == '<') { tdy13_s_puts(&p->linha, "&lt;"); p->col += 4; continue; }
            if (cp == '&') { tdy13_s_puts(&p->linha, "&amp;"); p->col += 5; continue; }
            if (cp == '>') { tdy13_s_puts(&p->linha, "&gt;"); p->col += 4; continue; }
            if (cp == AMP_SOLTO) { const char *a = cfg(p->d, TidyQuoteAmpersand) ? "&amp;" : "&"; tdy13_s_puts(&p->linha, a); p->col += (uint)strlen(a); continue; }
            put_char_texto(p, cp, 0);
            continue;
        }
        if (cp == ' ') { espaco_quebravel(p); continue; }
        if (cp == '\n') { espaco_quebravel(p); continue; }
        put_char_texto(p, cp, 0);
    }
}
static void put_cru(imp *p, const char *t, size_t n) {   /* script, style: os bytes como estão */
    for (size_t i = 0; i < n;) {
        unsigned cp;
        int m = tdy13_utf8_dec(t + i, n - i, &cp);
        i += (size_t)m;
        if (cp == '\n') { nova_linha(p); continue; }
        if (!representa(p, cp)) { char e[16]; snprintf(e, sizeof e, "&#%u;", cp); tdy13_s_puts(&p->linha, e); p->col += (uint)strlen(e); continue; }
        if (cp == AMP_SOLTO) cp = '&';
        tdy13_s_utf8(&p->linha, cp);
        p->col++;
    }
}
static void put_nome(imp *p, const char *nome, int maiusc) {
    char b[128];
    size_t k = 0;
    for (; nome[k] && k < sizeof b - 1; k++) b[k] = maiusc ? (char)toupper((unsigned char)nome[k]) : nome[k];
    b[k] = 0;
    put_s(p, b);
}
static void put_atributo(imp *p, tdy13_no *n, tdy13_attr *a, uint col_attr, int primeiro) {
    if (cfg(p->d, TidyIndentAttributes) && !primeiro && !p->xml) {
        nova_linha(p);
        uint s = p->ind;
        p->ind = col_attr;
        indenta(p);
        p->ind = s;
    } else if (primeiro) {                    /* entre o nome do elemento e o 1º atributo o tidy não quebra */
        indenta(p);
        tdy13_s_putc(&p->linha, ' ');
        p->col++;
    } else espaco_quebravel(p);
    put_nome(p, a->nome, p->maiusc_attr && !p->xhtml && !p->xml);
    const char *v = a->valor;
    if (!v) {
        if (!p->xml && !p->xhtml) return;
        v = a->nome;                       /* XHTML: checked="checked" */
    }
    (void)n;
    put_s(p, "=");
    marca_quebra(p, 0);
    unsigned aspa = a->aspa == '\'' ? '\'' : '"';   /* o tidy mantém o apóstrofo da entrada */
    put_cp(p, aspa);
    int quebra_valor = cfg(p->d, TidyWrapAttVals) != 0;
    for (size_t i = 0, k = strlen(v); i < k;) {
        unsigned cp;
        int m = tdy13_utf8_dec(v + i, k - i, &cp);
        i += (size_t)m;
        if (cp == ' ' && quebra_valor) { espaco_quebravel(p); continue; }
        if (cp == '<' && !p->xml && !p->xhtml) { put_cp(p, '<'); continue; }
        if (cp == '>') { put_cp(p, '>'); continue; }
        if (cp == '\'' && aspa == '\'') { put_s(p, "&#39;"); continue; }
        if (cp == '"' && aspa == '\'') { put_cp(p, '"'); continue; }
        put_char_texto(p, cp, 1);
    }
    put_cp(p, aspa);
}
static int bloco_saida(const tdy13_no *n);
static void etiqueta_inicio(imp *p, tdy13_no *n) {
    put_cp(p, '<');
    put_nome(p, n->nome, p->maiusc_tag && !p->xhtml && !p->xml);
    uint col_attr = p->col + 1;
    int primeiro = 1;
    for (tdy13_attr *a = n->attrs; a; a = a->prox) { put_atributo(p, n, a, col_attr, primeiro); primeiro = 0; }
    if (p->xhtml && !p->xml && tdy13_e(n, TidyTag_HTML) && !tdy13_attr_acha(n, "xmlns"))
        put_s(p, " xmlns=\"http://www.w3.org/1999/xhtml\"");
    if ((p->xml || p->xhtml) && cfg(p->d, TidyXmlSpace) && (mod(n) & M_PRE) && !tdy13_attr_acha(n, "xml:space"))
        put_s(p, " xml:space=\"preserve\"");
    if (n->tipo == TidyNode_StartEnd && (p->xml || p->xhtml)) put_s(p, p->xhtml ? " />" : "/>");
    else put_cp(p, '>');
    if (bloco_saida(n)) marca_quebra(p, 0);   /* o texto pode quebrar logo depois da etiqueta de um bloco */
}
static void etiqueta_fim(imp *p, tdy13_no *n) {
    if (p->esconde_fim && (mod(n) & M_FIMOPC)) return;
    put_s(p, "</");
    put_nome(p, n->nome, p->maiusc_tag && !p->xhtml && !p->xml);
    put_cp(p, '>');
}

static int bloco_saida(const tdy13_no *n);
static int tem_bloco(const tdy13_no *n) {
    for (const tdy13_no *f = n->filho; f; f = f->prox) if (bloco_saida(f) || f->tipo == TidyNode_DocType) return 1;
    return 0;
}
static int bloco_saida(const tdy13_no *n) {
    if (!e_elem(n)) return n->tipo == TidyNode_XmlDecl || n->tipo == TidyNode_DocType;
    if (!n->def) return 0;
    unsigned m = n->def->modelo;
    if (m & (M_HTML | M_LISTA | M_DEFL | M_TABELA | M_GRUPO | M_LINHA | M_CELULA | M_ITEM | M_DEFITEM | M_QUADROS)) return 1;
    if ((m & M_BLOCO) && !((m & M_INLINE) && n->pai && !bloco_saida(n->pai))) return 1;
    if (m & M_CABECA) return n->pai && (tdy13_e(n->pai, TidyTag_HEAD) || !(mod(n->pai) & M_INLINE));
    int id = n->def->id;
    if (id == TidyTag_OPTION || id == TidyTag_OPTGROUP || id == TidyTag_PARAM || id == TidyTag_AREA) return 1;
    if (m & M_MISTO) return tem_bloco(n) || (n->pai && (tdy13_e(n->pai, TidyTag_BODY) || tdy13_e(n->pai, TidyTag_HEAD)));
    return 0;
}
static int so_inline(const tdy13_no *n) { return !tem_bloco(n); }
static void imprime(imp *p, tdy13_no *n);
static void imprime_bloco(imp *p, tdy13_no *n, int id);
static void imprime_filhos(imp *p, tdy13_no *n) { for (tdy13_no *f = n->filho; f; f = f->prox) imprime(p, f); }

static void imprime_cru_bloco(imp *p, tdy13_no *n) {
    int script = tdy13_e(n, TidyTag_SCRIPT), style = tdy13_e(n, TidyTag_STYLE);
    etiqueta_inicio(p, n);
    tdy13_no *t = n->filho;
    if (t && t->tipo == TidyNode_Text && t->ntexto) {
        const char *s = t->texto;
        size_t k = t->ntexto;
        while (k && (s[0] == '\n' || s[0] == '\r')) { s++; k--; }
        while (k && (s[k - 1] == '\n' || s[k - 1] == ' ' || s[k - 1] == '\t' || s[k - 1] == '\r')) k--;
        nova_linha(p);
        int cdata = (p->xhtml || p->xml) && (script || style) && !strstr(s, "<![CDATA[");
        if (cdata) { tdy13_s_puts(&p->linha, script ? "//<![CDATA[" : "/*<![CDATA[*/"); p->col = 1; nova_linha(p); }
        put_cru(p, s, k);
        if (p->col) nova_linha(p);
        if (cdata) { tdy13_s_puts(&p->linha, script ? "//]]>" : "/*]]>*/"); p->col = 1; nova_linha(p); }
        indenta(p);
    }
    etiqueta_fim(p, n);
}
static void imprime_doctype(imp *p) {
    tdy13_doc *d = p->d;
    if (p->xml && !cfg(d, TidyXhtmlOut)) return;   /* output-xml sem output-xhtml: sem doctype (medido) */
    unsigned v = tdy13_versao_saida(d);
    if (!v) return;
    garante_linha(p);
    if (v == ~0u) {                          /* doctype "user" */
        if (!cfgs(d, TidyDoctype)) return;
        put_s(p, "<!DOCTYPE html PUBLIC \"");
        put_s(p, cfgs(d, TidyDoctype));
        put_s(p, "\">");
        nova_linha(p);
        return;
    }
    const tdy13_doctype *dt = tdy13_doctype_vers(v);
    if (!dt) return;
    put_s(p, "<!DOCTYPE ");
    marca_quebra(p, 0);                      /* o tidy só quebra o doctype depois de "<!DOCTYPE " */
    p->nao_apara = 1;
    put_s(p, "html PUBLIC \"");
    put_s(p, dt->fpi);
    put_s(p, "\"");
    if (dt->si && p->xhtml) {
        nova_linha(p);
        if (p->xhtml) put_s(p, "    ");
        put_s(p, "\"");
        put_s(p, dt->si);
        put_s(p, "\"");
    }
    put_s(p, ">");
    p->nao_apara = 0;
    nova_linha(p);
}

static void imprime(imp *p, tdy13_no *n) {
    tdy13_doc *d = p->d;
    switch (n->tipo) {
    case TidyNode_Root:
        imprime_filhos(p, n);
        return;
    case TidyNode_DocType:
        return;                               /* a saída põe o doctype escolhido (imprime_doctype) */
    case TidyNode_Text:
        if (n->pai && (mod(n->pai) & M_CRU)) { put_cru(p, n->texto, n->ntexto); return; }
        put_texto(p, n->texto, n->ntexto, p->em_pre);
        return;
    case TidyNode_Comment:
        if (cfg(d, TidyHideComments)) return;
        if (n->pai && bloco_saida(n->pai) && !(n->ant && !bloco_saida(n->ant) && n->ant->tipo != TidyNode_Comment)) garante_linha(p);
        put_s(p, "<!--");
        if (p->em_pre) { tdy13_s_puts(&p->linha, n->texto); } else put_cru(p, n->texto, n->ntexto);
        put_s(p, "-->");
        if (n->pai && (n->pai->tipo == TidyNode_Root || tdy13_e(n->pai, TidyTag_HEAD) || tdy13_e(n->pai, TidyTag_HTML))) nova_linha(p);
        return;
    case TidyNode_ProcIns:
        garante_linha(p);
        put_s(p, "<?");
        put_cru(p, n->texto, n->ntexto);
        put_s(p, p->xml || cfg(d, TidyXmlPIs) ? "?>" : ">");
        nova_linha(p);
        return;
    case TidyNode_XmlDecl:
        return;                               /* refeita por add-xml-decl */
    case TidyNode_CDATA:
        put_s(p, "<![CDATA[");
        put_cru(p, n->texto, n->ntexto);
        put_s(p, "]]>");
        return;
    case TidyNode_Section:
        put_s(p, "<![");
        put_cru(p, n->texto, n->ntexto);
        put_s(p, "]>");
        return;
    case TidyNode_Asp: put_s(p, "<%"); put_cru(p, n->texto, n->ntexto); put_s(p, "%>"); return;
    case TidyNode_Jste: put_s(p, "<#"); put_cru(p, n->texto, n->ntexto); put_s(p, "#>"); return;
    case TidyNode_Php: put_s(p, "<?php"); put_cru(p, n->texto, n->ntexto); put_s(p, "?>"); return;
    default: break;
    }
    if (n->tipo == TidyNode_End) return;
    /* elemento */
    if (p->xml && !p->xhtml && !n->def) {     /* XML genérico */
        int blocos = 0;
        for (tdy13_no *f = n->filho; f; f = f->prox) if (e_elem(f)) blocos = 1;
        garante_linha(p);
        etiqueta_inicio(p, n);
        if (n->tipo == TidyNode_StartEnd) { nova_linha(p); return; }
        if (blocos) {
            nova_linha(p);
            uint s = p->ind;
            if (p->modo_ind != TidyNoState) p->ind += p->passo;
            for (tdy13_no *f = n->filho; f; f = f->prox) {
                if (f->tipo == TidyNode_Text) {
                    int vazio = 1;
                    for (size_t k = 0; k < f->ntexto; k++) if (!isspace((unsigned char)f->texto[k])) vazio = 0;
                    if (vazio) continue;
                    garante_linha(p);
                }
                imprime(p, f);
            }
            p->ind = s;
            garante_linha(p);
        } else imprime_filhos(p, n);
        etiqueta_fim(p, n);
        nova_linha(p);
        return;
    }
    int id = id_de(n);
    if (id == TidyTag_TEXTAREA && n->tipo == TidyNode_Start) {
        /* textarea: o conteúdo vai numa linha própria, como está */
        garante_linha(p);
        etiqueta_inicio(p, n);
        nova_linha(p);
        if (n->filho && n->filho->tipo == TidyNode_Text) {
            int pre = p->em_pre;
            p->em_pre = 1;
            put_texto(p, n->filho->texto, n->filho->ntexto, 1);
            p->em_pre = pre;
            garante_linha(p);
        }
        uint s = p->ind;
        p->ind = 0;                           /* o fim do textarea não indenta */
        etiqueta_fim(p, n);
        p->ind = s;
        if (n->prox && (p->modo_ind == TidyNoState || bloco_saida(n->prox))) nova_linha(p);
        return;
    }
    if (id == TidyTag_BR) {
        if (cfg(d, TidyBreakBeforeBR)) garante_linha(p);
        etiqueta_inicio(p, n);
        nova_linha(p);
        return;
    }
    if (p->modo_ind != TidyNoState && n->tipo == TidyNode_Start
        && ((id == TidyTag_SELECT) || (id == TidyTag_SCRIPT && !(n->pai && tdy13_e(n->pai, TidyTag_HEAD))))) {
        /* com indent, select e o script do corpo ficam na linha como inline; as opções indentam por dentro */
        if (id == TidyTag_SCRIPT) { imprime_cru_bloco(p, n); nova_linha(p); return; }
        etiqueta_inicio(p, n);
        uint s = p->ind;
        p->ind += p->passo;
        imprime_filhos(p, n);
        garante_linha(p);
        p->ind = s;
        etiqueta_fim(p, n);
        return;
    }
    if (!bloco_saida(n)) {                    /* inline */
        if (n->def && (n->def->modelo & M_CRU) && n->tipo == TidyNode_Start) { imprime_cru_bloco(p, n); return; }
        int pre = p->em_pre;
        etiqueta_inicio(p, n);
        if (n->tipo == TidyNode_StartEnd) return;
        if (mod(n) & M_PRE) p->em_pre = 1;
        imprime_filhos(p, n);
        p->em_pre = pre;
        etiqueta_fim(p, n);
        return;
    }
    /* bloco */
    garante_linha(p);
    /* script e style no head: o tidy põe uma linha em branco antes, salvo logo depois de um meta/link/base de
       uma linha só */
    tdy13_no *ant = n->ant;
    while (ant && ((ant->tipo == TidyNode_Text && !ant->ntexto) || ant->tipo == TidyNode_DocType
                   || ant->tipo == TidyNode_XmlDecl))
        ant = ant->ant;
    if (p->modo_ind == TidyAutoState) {
        /* indent=auto: linha em branco entre um bloco e o que vem antes dele no mesmo pai (menos o pre); no head
           só depois de um elemento vazio que quebrou linha, no frameset nunca */
        if (n->pai && tdy13_e(n->pai, TidyTag_HEAD)) { if (ant && ant == p->ult_multi) nova_linha(p); }
        else if (n->pai && (tdy13_e(n->pai, TidyTag_FRAMESET) || n->pai->tipo == TidyNode_Root)) {}
        else if (ant && !(mod(n) & M_PRE) && !p->em_pre) nova_linha(p);
    } else if (n->pai && tdy13_e(n->pai, TidyTag_HEAD) && (id == TidyTag_SCRIPT || id == TidyTag_STYLE)
               && !(ant && ant == p->ult_simples))
        nova_linha(p);
    unsigned l0 = p->linhas;
    imprime_bloco(p, n, id);
    if (n->tipo == TidyNode_StartEnd && p->linhas - l0 == 1) p->ult_simples = n;
    if (n->tipo == TidyNode_StartEnd && p->linhas - l0 > 1) p->ult_multi = n;
}

/* indent=auto: quais blocos têm o conteúdo indentado (o mesmo critério que o tidy descreve na opção) */
static int indenta_auto(const tdy13_no *n) {
    if (!n->def || !n->filho) return 0;
    int id = n->def->id;
    unsigned m = n->def->modelo;
    if (id == TidyTag_TEXTAREA) return 0;
    if (id == TidyTag_LI || id == TidyTag_DT || id == TidyTag_DD || id == TidyTag_TD || id == TidyTag_TH)
        return tem_bloco(n);
    if ((m & M_TITULO) || id == TidyTag_HTML || id == TidyTag_P || id == TidyTag_TITLE) return 0;
    if ((m & (M_CAMPO | M_OBJETO)) || id == TidyTag_MAP) return 1;
    return !((m & M_INLINE) && !(m & M_BLOCO));
}

static void imprime_bloco(imp *p, tdy13_no *n, int id) {
    tdy13_doc *d = p->d;
    (void)d;
    if (p->esconde_fim && (id == TidyTag_HTML || id == TidyTag_HEAD || id == TidyTag_BODY) && !n->attrs) {
        /* hide-endtags: as etiquetas opcionais de html, head e body somem inteiras */
        imprime_filhos(p, n);
        garante_linha(p);
        return;
    }
    if (n->tipo != TidyNode_StartEnd && n->def && (n->def->modelo & M_CRU) && !(n->def->modelo & M_PRE)) {
        imprime_cru_bloco(p, n);
        nova_linha(p);
        return;
    }
    etiqueta_inicio(p, n);
    if (n->tipo == TidyNode_StartEnd) { nova_linha(p); return; }
    if (mod(n) & M_PRE) {
        int pre = p->em_pre;
        uint s = p->ind;
        p->em_pre = 1;
        nova_linha(p);                        /* o tidy abre e fecha o pre em linha própria */
        p->ind = 0;
        imprime_filhos(p, n);
        garante_linha(p);
        p->em_pre = pre;
        etiqueta_fim(p, n);
        p->ind = s;
        nova_linha(p);
        return;
    }
    int contem = tem_bloco(n) || (mod(n) & (M_HTML | M_LISTA | M_DEFL | M_TABELA | M_GRUPO | M_LINHA | M_QUADROS));
    if (id == TidyTag_HEAD || id == TidyTag_HTML || id == TidyTag_BODY) contem = 1;
    if (id == TidyTag_TITLE || id == TidyTag_OPTION) contem = 0;
    int sim = p->modo_ind == TidyYesState, aut = p->modo_ind == TidyAutoState;
    if (aut) contem = indenta_auto(n) || id == TidyTag_HTML || id == TidyTag_HEAD || id == TidyTag_BODY;
    int indenta_aqui = sim || (aut && contem);
    if (id == TidyTag_HTML && !sim) indenta_aqui = 0;
    /* com indent, o tidy põe depois de um bloco o texto/inline que vem em seguida na mesma linha */
    int cola = (sim || aut) && n->prox && n->prox->tipo != TidyNode_Comment
               && (!bloco_saida(n->prox) || tdy13_e(n->prox, TidyTag_SCRIPT));
    if (!n->filho) {
        if (id == TidyTag_BODY) nova_linha(p);
        etiqueta_fim(p, n);
        nova_linha(p);
        return;
    }
    int sem_ind = id == TidyTag_LI || id == TidyTag_DT || id == TidyTag_DD || id == TidyTag_TD || id == TidyTag_TH;
    if ((sim && id == TidyTag_LI) || (aut && contem && sem_ind)) {
        /* no indent=yes o li não indenta: o conteúdo segue a etiqueta e o fim vai para a linha seguinte */
        uint s = p->ind;
        p->ind += p->passo;
        imprime_filhos(p, n);
        p->ind = s;
        garante_linha(p);
        etiqueta_fim(p, n);
        if (!cola) nova_linha(p);
        return;
    }
    if (contem || sim) {
        uint s = p->ind;
        nova_linha(p);
        if (indenta_aqui) p->ind += p->passo;
        imprime_filhos(p, n);
        garante_linha(p);
        p->ind = s;
        etiqueta_fim(p, n);
        if (!cola) nova_linha(p);
        return;
    }
    (void)so_inline;
    imprime_filhos(p, n);
    etiqueta_fim(p, n);
    if (!cola) nova_linha(p);
}

static void meta_gerador(tdy13_doc *d) {
    tdy13_no *head = head_de(d);
    if (!head) return;
    for (tdy13_no *f = head->filho; f; f = f->prox)
        if (tdy13_e(f, TidyTag_META)) {
            tdy13_attr *a = tdy13_attr_acha(f, "name");
            if (a && a->valor && !tdy13_casecmp(a->valor, "generator")) {
                tdy13_attr *c = tdy13_attr_acha(f, "content");
                if (c && c->valor && !strncmp(c->valor, "HTML Tidy", 9)) {
                    char v[160];
                    snprintf(v, sizeof v, "HTML Tidy for Mac OS X (vers %s), see www.w3.org", tdy13_marca());
                    tdy13_free(c->valor);
                    c->valor = tdy13_strdup(v);
                }
                return;
            }
        }
    tdy13_no *m = tdy13_no_elem(d, "meta");
    char v[160];
    snprintf(v, sizeof v, "HTML Tidy for Mac OS X (vers %s), see www.w3.org", tdy13_marca());
    tdy13_attr_poe(m, "name", "generator");
    tdy13_attr_poe(m, "content", v);
    if (head->filho) tdy13_no_insere_antes(head->filho, m);
    else tdy13_no_anexa(head, m);
}
static void prepara(imp *p, tdy13_doc *d) {
    memset(p, 0, sizeof *p);
    p->d = d;
    p->enc = (int)cfg(d, TidyOutCharEncoding);
    p->xml = saida_xml(d);
    p->xhtml = saida_xhtml(d) || (p->xml && !d->xml_entrada);
    p->maiusc_tag = cfg(d, TidyUpperCaseTags) != 0;
    p->maiusc_attr = cfg(d, TidyUpperCaseAttrs) != 0;
    p->esconde_fim = cfg(d, TidyHideEndTags) && !p->xml && !p->xhtml;
    p->wrap = (uint)cfg(d, TidyWrapLen);
    p->passo = (uint)cfg(d, TidyIndentSpaces);
    p->modo_ind = (int)cfg(d, TidyIndentContent);
}
int tdy13_grava(tdy13_doc *d, TidyOutputSink *sink) {
    if (!d->raiz) return tdy13_status(d);
    if (d->erros && !cfg(d, TidyForceOutput)) return tdy13_status(d);
    if (!cfg(d, TidyShowMarkup)) return tdy13_status(d);
    imp p;
    prepara(&p, d);
    p.s = sink;

    int bom = cfg(d, TidyOutputBOM) == TidyYesState || (cfg(d, TidyOutputBOM) == TidyAutoState && d->bom_entrada);
    if (bom && (p.enc == E_UTF8 || p.enc == E_UTF16 || p.enc == E_UTF16LE || p.enc == E_UTF16BE)) cp_saida(&p, 0xFEFF);
    if (cfg(d, TidyBodyOnly) && !d->xml_entrada) {
        tdy13_no *body = body_de(d);
        if (body) imprime_filhos(&p, body);
    } else {
        if ((p.xml || p.xhtml) && cfg(d, TidyXmlDecl)) {
            put_s(&p, "<?xml version=\"1.0\"");
            if (p.enc != E_UTF8 && p.enc != E_RAW) {
                static const char *const iana[] = {"", "us-ascii", "iso-8859-15", "iso-8859-1", "utf-8", "iso-2022",
                                                   "macintosh", "windows-1252", "ibm00858", "utf-16le", "utf-16be",
                                                   "utf-16", "big5", "shift_jis"};
                put_s(&p, " encoding=\"");
                put_s(&p, iana[p.enc]);
                put_s(&p, "\"");
            }
            put_s(&p, "?>");
            nova_linha(&p);
        } else if (p.xml) {
            for (tdy13_no *f = d->raiz->filho; f; f = f->prox)
                if (f->tipo == TidyNode_XmlDecl) { put_s(&p, "<?"); put_cru(&p, f->texto, f->ntexto); put_s(&p, "?>"); nova_linha(&p); }
        }
        tdy13_no *f = d->raiz->filho;
        if (!d->xml_entrada) {
            for (; f && (f->tipo == TidyNode_Comment || f->tipo == TidyNode_ProcIns || f->tipo == TidyNode_XmlDecl
                         || (f->tipo == TidyNode_Text && !f->ntexto)); f = f->prox) {
                imprime(&p, f);
                garante_linha(&p);
            }
            unsigned l0 = p.linhas;
            imprime_doctype(&p);
            if (p.modo_ind == TidyAutoState && p.linhas > l0) nova_linha(&p);
        }
        for (; f; f = f->prox) imprime(&p, f);
    }
    if (p.col) nova_linha(&p);
    if (cfg(d, TidyBodyOnly) && !d->xml_entrada) nova_linha(&p);    /* o tidy fecha o corpo com uma linha vazia */
    tdy13_s_free(&p.linha);
    return tdy13_status(d);
}
/* tidyNodeGetText: o nó (e o que ele contém) como a gravação o escreveria, sem quebrar linhas */
void tdy13_texto_escapado(tdy13_doc *d, tdy13_no *n, TidyBuffer *buf) {
    imp p;
    prepara(&p, d);
    p.buf = buf;
    p.wrap = 0;
    p.modo_ind = TidyNoState;
    for (tdy13_no *a = n->pai; a; a = a->pai) if (mod(a) & M_PRE) p.em_pre = 1;
    p.nao_apara = 1;
    imprime(&p, n);
    if (p.linha.n || !p.linhas) { despeja_linha(&p, p.linha.n); fim_de_linha(&p); }
    tdy13_s_free(&p.linha);
}
