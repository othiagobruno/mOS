/*
 * mOS libSystem — libtidy (onda 13): leitura do documento. Decodifica a entrada (input-encoding, BOM), separa os
 * itens (etiquetas, texto com entidades, comentários, doctype, PI, CDATA, seções, ASP/JSTE/PHP) e monta a árvore com
 * os reparos do HTML: html/head/body implícitos, fechamentos que faltam, inline reaberto depois de um bloco, listas,
 * definições, tabelas e opções inferidas, elementos do head fora do lugar, etiquetas desconhecidas descartadas.
 * Na entrada XML (input-xml) só aninha pelos nomes. Código original do mOS.
 */
#include "tidy_onda13.h"

#define AMP_SOLTO 0xF026u          /* & sem entidade: sai como &amp; ou & conforme quote-ampersand */

typedef struct {
    tdy13_doc *d;
    unsigned *cp;               /* entrada decodificada, \r\n e \r já como \n */
    size_t n, i;
    uint linha, col;            /* posição de cp[i] */
    int xml;
    /* montagem */
    tdy13_no *raiz, *html, *head, *body, *frameset;
    tdy13_no **pilha;
    int npilha, cappilha;
    tdy13_no *reabrir[16];      /* inline fechados por um bloco, reabertos no próximo conteúdo */
    int nreabrir;
    int viu_conteudo, avisou_doctype, fim_head;
    /* avisos de caractere da decodificação, soltos quando o léxico passa pela posição */
    struct { size_t pos; unsigned cod; int descarta; } *avc;
    int navc, capavc, iavc;
} lex;

/* ================================================================ decodificação */
static unsigned le_bytes(TidyInputSource *src, unsigned char **out, size_t *n) {
    size_t cap = 4096, k = 0;
    unsigned char *b = tdy13_malloc(cap);
    for (;;) {
        if (src->eof && src->eof(src->sourceData)) break;
        int c = src->getByte(src->sourceData);
        if (c < 0 || (unsigned)c == EndOfStream) break;
        if (k == cap) { cap *= 2; b = tdy13_realloc(b, cap); }
        b[k++] = (unsigned char)c;
    }
    *out = b;
    *n = k;
    return 0;
}
static void aviso_char(lex *L, size_t pos, unsigned cod, int descarta) {
    if (L->navc == L->capavc) {
        L->capavc = L->capavc ? L->capavc * 2 : 16;
        L->avc = tdy13_realloc(L->avc, (size_t)L->capavc * sizeof *L->avc);
    }
    L->avc[L->navc].pos = pos;
    L->avc[L->navc].cod = cod;
    L->avc[L->navc].descarta = descarta;
    L->navc++;
}
static void decodifica(lex *L, const unsigned char *b, size_t n, int enc) {
    tdy13_doc *d = L->d;
    L->cp = tdy13_malloc((n + 1) * sizeof(unsigned));
    size_t k = 0, i = 0;
    d->bom_entrada = 0;
    if (n >= 3 && b[0] == 0xEF && b[1] == 0xBB && b[2] == 0xBF) { enc = E_UTF8; i = 3; d->bom_entrada = 1; }
    else if (n >= 2 && b[0] == 0xFE && b[1] == 0xFF) { enc = E_UTF16BE; i = 2; d->bom_entrada = 1; }
    else if (n >= 2 && b[0] == 0xFF && b[1] == 0xFE) { enc = E_UTF16LE; i = 2; d->bom_entrada = 1; }
    else if (enc == E_UTF16) enc = E_UTF16BE;
    d->xml_entrada = 0;
    uint linha = 1;
    while (i < n) {
        unsigned c;
        switch (enc) {
        case E_UTF8: {
            int m = tdy13_utf8_dec((const char *)b + i, n - i, &c);
            if (c == 0xFFFD && b[i] >= 0x80)
                tdy13_relata(d, TidyWarning, linha, 1, "invalid UTF-8 bytes (char. code 0x%02X)", b[i]);
            i += (size_t)m;
            break;
        }
        case E_UTF16LE: case E_UTF16BE: {
            if (i + 1 >= n) { i = n; continue; }
            c = enc == E_UTF16LE ? (unsigned)(b[i] | b[i + 1] << 8) : (unsigned)(b[i] << 8 | b[i + 1]);
            i += 2;
            if (c >= 0xD800 && c < 0xDC00 && i + 1 < n) {
                unsigned c2 = enc == E_UTF16LE ? (unsigned)(b[i] | b[i + 1] << 8) : (unsigned)(b[i] << 8 | b[i + 1]);
                if (c2 >= 0xDC00 && c2 < 0xE000) { c = 0x10000 + ((c - 0xD800) << 10) + (c2 - 0xDC00); i += 2; }
            }
            break;
        }
        case E_MAC: c = b[i] < 0x80 ? b[i] : tdy13_macroman[b[i] - 0x80]; i++; break;
        case E_WIN1252:
            c = b[i] >= 0x80 && b[i] < 0xA0 ? tdy13_win1252[b[i] - 0x80] : b[i];
            if (c == 0xFFFD) { aviso_char(L, k, b[i], 1); i++; continue; }   /* sem caractere no Windows-1252 */
            i++;
            break;
        case E_LATIN0: c = b[i] >= 0xA0 ? tdy13_latin0[b[i] - 0xA0] : b[i]; i++; break;
        case E_IBM858: c = b[i] < 0x80 ? b[i] : tdy13_ibm858[b[i] - 0x80]; i++; break;
        case E_LATIN1: case E_ASCII:
            c = b[i++];
            if (c >= 0x80 && c < 0xA0) {     /* C1 do latin1: no texto real são os caracteres do Windows-1252 */
                unsigned w = tdy13_win1252[c - 0x80];
                aviso_char(L, k, c, w == 0xFFFD);
                if (w == 0xFFFD) continue;   /* sem caractere no Windows-1252: o tidy descarta */
                c = w;
            }
            break;
        default: c = b[i++]; break;          /* raw, iso2022, big5, shiftjis: os bytes passam */
        }
        if (c == '\r') { if (i < n && b[i] == '\n' && enc != E_UTF16LE && enc != E_UTF16BE) i++; c = '\n'; }
        if (c == '\n') linha++;
        L->cp[k++] = c;
    }
    L->cp[k] = 0;
    L->n = k;
}

/* ================================================================ leitura */
static unsigned at(lex *L, size_t k) { return L->i + k < L->n ? L->cp[L->i + k] : 0; }
static unsigned avanca(lex *L) {
    while (L->iavc < L->navc && L->avc[L->iavc].pos <= L->i) {
        tdy13_relata(L->d, TidyWarning, L->linha, L->col, L->avc[L->iavc].descarta ? "discarding invalid character code %u"
                     : "replacing invalid character code %u", L->avc[L->iavc].cod);
        L->iavc++;
    }
    if (L->i >= L->n) return 0;
    unsigned c = L->cp[L->i++];
    if (c == '\n') { L->linha++; L->col = 1; }
    else if (c == '\t') L->col += (uint)cfg(L->d, TidyTabSize) - ((L->col - 1) % (uint)(cfg(L->d, TidyTabSize) ? cfg(L->d, TidyTabSize) : 8));
    else L->col++;
    return c;
}
static int casa(lex *L, const char *s) {        /* compara sem caixa com o que vem */
    for (size_t k = 0; s[k]; k++) {
        unsigned c = at(L, k);
        if (c > 127 || tolower((int)c) != tolower((unsigned char)s[k])) return 0;
    }
    return 1;
}
static int letra(unsigned c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static int nomec(unsigned c) {
    return letra(c) || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == ':' || c == '.' || c > 127;
}
static int espaco(unsigned c) { return c == ' ' || c == '\t' || c == '\n' || c == '\f' || c == 0x200B; }

/* entidade a partir de cp[i] == '&'; devolve o caractere (AMP_SOLTO sem entidade) */
static unsigned entidade(lex *L, int em_atributo) {
    uint li = L->linha, co = L->col;
    avanca(L);
    if (at(L, 0) == '#') {
        size_t k = 1;
        int hex = at(L, 1) == 'x' || at(L, 1) == 'X';
        if (hex) k++;
        unsigned v = 0;
        size_t ini = k;
        for (;; k++) {
            unsigned c = at(L, k);
            if (c >= '0' && c <= '9') v = v * (hex ? 16 : 10) + (c - '0');
            else if (hex && c < 128 && isxdigit((int)c)) v = v * 16 + (unsigned)(tolower((int)c) - 'a' + 10);
            else break;
        }
        if (k == ini || !cfg(L->d, TidyNCR)) {
            tdy13_relata(L->d, TidyWarning, li, co, "unescaped & which should be written as &amp;");
            return AMP_SOLTO;
        }
        for (size_t j = 0; j < k; j++) avanca(L);
        if (at(L, 0) == ';') avanca(L);
        else tdy13_relata(L->d, TidyWarning, li, co, "numeric character reference doesn't end in ';'");
        if (v >= 0x80 && v < 0xA0) {      /* referências C1: como o Windows-1252 */
            unsigned w = tdy13_win1252[v - 0x80];
            tdy13_relata(L->d, TidyWarning, li, co, "replacing invalid numeric character reference %u", v);
            v = w;
        }
        if (!v || v > 0x10FFFF) v = 0xFFFD;
        return v;
    }
    char nome[40];
    size_t k = 0;
    while (k < sizeof nome - 1 && at(L, k) < 128 && isalnum((int)at(L, k))) { nome[k] = (char)at(L, k); k++; }
    nome[k] = 0;
    unsigned cp;
    if (k && tdy13_entidade_cp(nome, k, &cp)) {
        for (size_t j = 0; j < k; j++) avanca(L);
        if (at(L, 0) == ';') avanca(L);
        else if (em_atributo && at(L, 0) == '=') return AMP_SOLTO;   /* "?a=1&copy=2" num URI não é entidade */
        else tdy13_relata(L->d, TidyWarning, li, co, "entity \"&%s\" doesn't end in ';'", nome);
        if (cp == 39 && !L->xml && !cfg(L->d, TidyXmlOut) && !cfg(L->d, TidyXhtmlOut))
            tdy13_relata(L->d, TidyWarning, li, co, "named entity &apos; only defined in XML/XHTML");
        return cp;
    }
    /* prefixo mais longo que é entidade (&copy2 -> ©2) */
    for (size_t m = k; m > 1; m--)
        if (tdy13_entidade_cp(nome, m, &cp) && cp < 256) {
            for (size_t j = 0; j < m; j++) avanca(L);
            tdy13_relata(L->d, TidyWarning, li, co, "entity \"&%.*s\" doesn't end in ';'", (int)m, nome);
            return cp;
        }
    if (k) tdy13_relata(L->d, TidyWarning, li, co, "unescaped & or unknown entity \"&%s\"", nome);
    else if (!em_atributo) tdy13_relata(L->d, TidyWarning, li, co, "unescaped & which should be written as &amp;");
    return AMP_SOLTO;
}

/* ================================================================ montagem */
static tdy13_no *topo(lex *L) { return L->npilha ? L->pilha[L->npilha - 1] : L->raiz; }
static void empilha(lex *L, tdy13_no *n) {
    if (L->npilha == L->cappilha) {
        L->cappilha = L->cappilha ? L->cappilha * 2 : 32;
        L->pilha = tdy13_realloc(L->pilha, (size_t)L->cappilha * sizeof *L->pilha);
    }
    L->pilha[L->npilha++] = n;
}
static unsigned mod(const tdy13_no *n) { return n && n->def ? n->def->modelo : 0; }
static int id_de(const tdy13_no *n) { return n && n->def ? n->def->id : -1; }
static int fim_opcional(const tdy13_no *n) { return (mod(n) & M_FIMOPC) != 0; }
static const char *nm(const tdy13_no *n) { return n->nome ? n->nome : "?"; }

static void avisa_falta(lex *L, tdy13_no *n, const char *antes, int fim) {
    if (n->implicito && fim_opcional(n)) return;
    if (fim_opcional(n)) return;
    if (antes) tdy13_relata(L->d, TidyWarning, L->linha, L->col, "missing </%s> before %s%s>", nm(n), fim ? "</" : "<", antes);
    else tdy13_relata(L->d, TidyWarning, L->linha, L->col, "missing </%s>", nm(n));
}
static int formatacao(const tdy13_no *n) {
    switch (id_de(n)) {
    case TidyTag_B: case TidyTag_I: case TidyTag_U: case TidyTag_S: case TidyTag_STRIKE: case TidyTag_EM:
    case TidyTag_STRONG: case TidyTag_FONT: case TidyTag_BIG: case TidyTag_SMALL: case TidyTag_TT: case TidyTag_CODE:
    case TidyTag_KBD: case TidyTag_VAR: case TidyTag_CITE: case TidyTag_DFN: case TidyTag_SAMP: case TidyTag_SUB:
    case TidyTag_SUP: case TidyTag_BLINK:
        return 1;
    }
    return 0;
}
static void desempilha_ate(lex *L, int k) { if (L->npilha > k) L->npilha = k; }
/* tira do topo até (sem incluir) o índice k, avisando os fechamentos que faltam */
static void fecha_acima(lex *L, int k, const char *por, int fim, int guarda) {
    while (L->npilha > k) {
        tdy13_no *n = L->pilha[L->npilha - 1];
        avisa_falta(L, n, por, fim);
        if (guarda && formatacao(n) && L->nreabrir < 16) L->reabrir[L->nreabrir++] = n;
        L->npilha--;
    }
}
static int aceita_bloco(const tdy13_no *n) {
    if (!n || n == n->pai) return 1;
    if (!n->def) return 0;
    switch (n->def->id) {
    case TidyTag_P: case TidyTag_H1: case TidyTag_H2: case TidyTag_H3: case TidyTag_H4: case TidyTag_H5: case TidyTag_H6:
    case TidyTag_PRE: case TidyTag_ADDRESS: case TidyTag_DT: case TidyTag_CAPTION: case TidyTag_LEGEND:
    case TidyTag_LISTING: case TidyTag_XMP: case TidyTag_DIR: case TidyTag_MENU:
        return 0;
    case TidyTag_BODY: case TidyTag_DIV: case TidyTag_BLOCKQUOTE: case TidyTag_CENTER: case TidyTag_FORM:
    case TidyTag_FIELDSET: case TidyTag_LI: case TidyTag_DD: case TidyTag_TD: case TidyTag_TH: case TidyTag_NOSCRIPT:
    case TidyTag_NOFRAMES: case TidyTag_OBJECT: case TidyTag_APPLET: case TidyTag_IFRAME: case TidyTag_INS:
    case TidyTag_DEL: case TidyTag_BUTTON: case TidyTag_MAP: case TidyTag_LAYER: case TidyTag_MULTICOL:
    case TidyTag_NOLAYER: case TidyTag_NOSAVE: case TidyTag_ALIGN: case TidyTag_HTML:
        return 1;
    }
    return (n->def->modelo & M_NOVA) && (n->def->modelo & M_BLOCO);
}
static int e_bloco(const tdy13_etiqueta *t) {
    return t && (t->modelo & (M_BLOCO | M_LISTA | M_DEFL)) && !(t->modelo & M_INLINE && !(t->modelo & M_BLOCO));
}
static int indice(lex *L, int tag, int ate_celula) {
    for (int k = L->npilha - 1; k >= 0; k--) {
        int id = id_de(L->pilha[k]);
        if (id == tag) return k;
        if (ate_celula && (id == TidyTag_TD || id == TidyTag_TH || id == TidyTag_TABLE || id == TidyTag_CAPTION)) return -1;
        if (id == TidyTag_BODY) return -1;
    }
    return -1;
}

static void garante_html(lex *L) {
    if (L->html) return;
    L->html = tdy13_no_elem(L->d, "html");
    tdy13_no_anexa(L->raiz, L->html);
    L->npilha = 0;
    empilha(L, L->html);
}
static void garante_head(lex *L) {
    garante_html(L);
    if (L->head) return;
    L->head = tdy13_no_elem(L->d, "head");
    tdy13_no_anexa(L->html, L->head);
}
static void fecha_head(lex *L) {
    int k = indice(L, TidyTag_HEAD, 0);
    if (k >= 0) desempilha_ate(L, k);
    L->fim_head = 1;
}
static void garante_body(lex *L) {
    garante_head(L);
    if (L->body || L->frameset) return;
    fecha_head(L);
    L->body = tdy13_no_elem(L->d, "body");
    tdy13_no_anexa(L->html, L->body);
    desempilha_ate(L, 1);
    empilha(L, L->body);
}
static void insere(lex *L, tdy13_no *n) { tdy13_no_anexa(topo(L), n); }
static tdy13_no *clona(lex *L, tdy13_no *o) {
    tdy13_no *n = tdy13_no_elem(L->d, o->nome);
    n->def = o->def;
    for (tdy13_attr *a = o->attrs; a; a = a->prox) tdy13_attr_poe(n, a->nome, a->valor);
    n->linha = L->linha;
    n->coluna = L->col;
    return n;
}
static void reabre(lex *L) {
    if (!L->nreabrir) return;
    int k = L->nreabrir;
    L->nreabrir = 0;
    for (int j = 0; j < k; j++) {
        tdy13_relata(L->d, TidyWarning, L->linha, L->col, "inserting implicit <%s>", nm(L->reabrir[j]));
        tdy13_no *n = clona(L, L->reabrir[j]);
        insere(L, n);
        empilha(L, n);
    }
}

/* conteúdo dentro de table/tbody/tr que não é parte da tabela: célula implícita */
static void celula_implicita(lex *L) {
    int id = id_de(topo(L));
    if (id == TidyTag_TABLE || id == TidyTag_TBODY || id == TidyTag_THEAD || id == TidyTag_TFOOT) {
        tdy13_relata(L->d, TidyWarning, L->linha, L->col, "missing <tr>");
        tdy13_no *tr = tdy13_no_elem(L->d, "tr");
        insere(L, tr);
        empilha(L, tr);
        id = TidyTag_TR;
    }
    if (id == TidyTag_TR) {
        tdy13_relata(L->d, TidyWarning, L->linha, L->col, "missing <td>");
        tdy13_no *td = tdy13_no_elem(L->d, "td");
        insere(L, td);
        empilha(L, td);
    }
}
static int em_tabela(lex *L) {
    int id = id_de(topo(L));
    return id == TidyTag_TABLE || id == TidyTag_TBODY || id == TidyTag_THEAD || id == TidyTag_TFOOT || id == TidyTag_TR;
}

static void doctype_ausente(lex *L) {
    if (L->viu_conteudo) return;
    L->viu_conteudo = 1;
    if (!L->d->tem_doctype && !L->xml && !L->avisou_doctype) {
        L->avisou_doctype = 1;
        tdy13_relata(L->d, TidyWarning, 1, 1, "missing <!DOCTYPE> declaration");
    }
}

static void texto(lex *L, tdy13_str *t, uint li, uint co) {
    if (!t->n) return;
    int so_espaco = 1;
    for (size_t k = 0; k < t->n; k++) if (!espaco((unsigned char)t->p[k])) { so_espaco = 0; break; }
    if (L->xml) {
        if (!L->npilha && so_espaco) return;
    } else {
        if (so_espaco && (!L->body || topo(L) == L->head || topo(L) == L->html) && !L->frameset) return;
        if (so_espaco && L->frameset && !L->body) return;
        if (!so_espaco) doctype_ausente(L);
        if (!L->body && !L->frameset) {
            if (so_espaco) return;
            tdy13_relata(L->d, TidyWarning, li, co, "plain text isn't allowed in <head> elements");
            garante_body(L);
        }
        if (L->frameset && !L->body) {          /* texto no frameset vai para o noframes > body */
            int k = indice(L, TidyTag_NOFRAMES, 0);
            if (k < 0) {
                tdy13_no *nf = tdy13_no_elem(L->d, "noframes");
                tdy13_no_anexa(L->frameset, nf);
                empilha(L, nf);
            }
            L->body = tdy13_no_elem(L->d, "body");
            insere(L, L->body);
            empilha(L, L->body);
        }
        if (em_tabela(L)) {
            if (so_espaco) return;
            celula_implicita(L);
        }
        if (!so_espaco) reabre(L);
        int id = id_de(topo(L));
        if (id == TidyTag_UL || id == TidyTag_OL || id == TidyTag_DIR || id == TidyTag_MENU) {
            if (so_espaco) return;
            tdy13_relata(L->d, TidyWarning, li, co, "missing <li>");
            tdy13_no *n = tdy13_no_elem(L->d, "li");
            insere(L, n);
            empilha(L, n);
        } else if (id == TidyTag_DL) {
            if (so_espaco) return;
            tdy13_no *n = tdy13_no_elem(L->d, "dd");
            tdy13_relata(L->d, TidyWarning, li, co, "missing <dd>");
            insere(L, n);
            empilha(L, n);
        } else if (id == TidyTag_SELECT || id == TidyTag_OPTGROUP) {
            if (so_espaco) return;
            tdy13_relata(L->d, TidyWarning, li, co, "discarding unexpected plain text");
            return;
        }
    }
    tdy13_no *p = topo(L);
    if (p->ultimo && p->ultimo->tipo == TidyNode_Text) {       /* junta com o texto anterior */
        tdy13_no *u = p->ultimo;
        u->texto = tdy13_realloc(u->texto, u->ntexto + t->n + 1);
        memcpy(u->texto + u->ntexto, t->p, t->n);
        u->ntexto += t->n;
        u->texto[u->ntexto] = 0;
        return;
    }
    tdy13_no *n = tdy13_no_novo(TidyNode_Text);
    n->texto = tdy13_strndup(t->p, t->n);
    n->ntexto = t->n;
    n->linha = li;
    n->coluna = co;
    tdy13_no_anexa(p, n);
}
static int preserva(lex *L) {
    for (int k = L->npilha - 1; k >= 0; k--) if (mod(L->pilha[k]) & M_PRE) return 1;
    return 0;
}

/* nó especial (comentário, PI...) no ponto atual */
static void especial(lex *L, int tipo, tdy13_str *t, uint li, uint co) {
    tdy13_no *n = tdy13_no_novo(tipo);
    n->texto = t->p ? t->p : tdy13_strdup("");
    n->ntexto = t->n;
    t->p = 0;
    t->n = t->cap = 0;
    n->linha = li;
    n->coluna = co;
    tdy13_no *p = topo(L);
    if (!L->xml && (tipo == TidyNode_Asp || tipo == TidyNode_Php || tipo == TidyNode_Jste) && !L->html) {
        tdy13_no_anexa(L->raiz, n);
        return;
    }
    if (!L->xml && L->head && p == L->html && L->body == 0 && tipo != TidyNode_Comment) p = L->head;
    tdy13_no_anexa(p, n);
}

/* ---- atributos */
static void atributo_repetido(lex *L, tdy13_no *n, tdy13_attr *velho, const char *nome, char *valor, int aspa) {
    tdy13_doc *d = L->d;
    int cls = !tdy13_casecmp(nome, "class"), sty = !tdy13_casecmp(nome, "style");
    if ((cls && cfg(d, TidyJoinClasses)) || (sty && cfg(d, TidyJoinStyles))) {
        tdy13_str s = {0};
        tdy13_s_puts(&s, velho->valor ? velho->valor : "");
        if (s.n && valor && *valor) tdy13_s_puts(&s, cls ? " " : "; ");
        tdy13_s_puts(&s, valor ? valor : "");
        tdy13_free(velho->valor);
        velho->valor = s.p;
        tdy13_relata(d, TidyWarning, L->linha, L->col, "<%s> joining values of repeated attribute \"%s\"", nm(n), nome);
        tdy13_free(valor);
        return;
    }
    if (cfg(d, TidyDuplicateAttrs) == TidyKeepLast) {
        tdy13_relata(d, TidyWarning, L->linha, L->col, "<%s> dropping value \"%s\" for repeated attribute \"%s\"", nm(n),
                     velho->valor ? velho->valor : "", nome);
        tdy13_free(velho->valor);
        velho->valor = valor;
        velho->aspa = aspa;
    } else {
        tdy13_relata(d, TidyWarning, L->linha, L->col, "<%s> dropping value \"%s\" for repeated attribute \"%s\"", nm(n),
                     valor ? valor : "", nome);
        tdy13_free(valor);
    }
}
static void le_atributos(lex *L, tdy13_no *n, int *auto_fecha) {
    *auto_fecha = 0;
    for (;;) {
        while (espaco(at(L, 0))) avanca(L);
        unsigned c = at(L, 0);
        if (!c) { tdy13_relata(L->d, TidyWarning, L->linha, L->col, "<%s> missing '>' for end of tag", nm(n)); return; }
        if (c == '>') { avanca(L); return; }
        if (c == '/' && at(L, 1) == '>') { avanca(L); avanca(L); *auto_fecha = 1; return; }
        if (c == '<') { tdy13_relata(L->d, TidyWarning, L->linha, L->col, "<%s> missing '>' for end of tag", nm(n)); return; }
        if (c == '"' || c == '\'' || c == '=' || c == '/') {
            tdy13_relata(L->d, TidyWarning, L->linha, L->col, "<%s> unexpected or duplicate quote mark", nm(n));
            avanca(L);
            continue;
        }
        tdy13_str nome = {0};
        while (at(L, 0) && !espaco(at(L, 0)) && at(L, 0) != '=' && at(L, 0) != '>' && !(at(L, 0) == '/' && at(L, 1) == '>')
               && at(L, 0) != '<') {
            unsigned ch = avanca(L);
            tdy13_s_utf8(&nome, L->xml ? ch : (ch < 128 ? (unsigned)tolower((int)ch) : ch));
        }
        while (espaco(at(L, 0))) avanca(L);
        char *valor = 0;
        int aspa = 0;
        if (at(L, 0) == '=') {
            avanca(L);
            while (espaco(at(L, 0))) avanca(L);
            tdy13_str v = {0};
            unsigned q = at(L, 0);
            int literal = cfg(L->d, TidyLiteralAttribs) != 0;
            if (q == '"' || q == '\'') {
                aspa = (int)q;
                avanca(L);
                while (at(L, 0) && at(L, 0) != q) {
                    unsigned ch = at(L, 0);
                    if (ch == '&') { unsigned e = entidade(L, 1); tdy13_s_utf8(&v, e == AMP_SOLTO ? '&' : e); continue; }
                    avanca(L);
                    if (!literal && (ch == '\n' || ch == '\t')) ch = ' ';
                    tdy13_s_utf8(&v, ch);
                }
                if (at(L, 0) == q) avanca(L);
                else tdy13_relata(L->d, TidyWarning, L->linha, L->col, "<%s> attribute with missing trailing quote mark", nm(n));
            } else {
                while (at(L, 0) && !espaco(at(L, 0)) && at(L, 0) != '>' && !(at(L, 0) == '/' && at(L, 1) == '>' && !L->xml)) {
                    unsigned ch = at(L, 0);
                    if (ch == '&') { unsigned e = entidade(L, 1); tdy13_s_utf8(&v, e == AMP_SOLTO ? '&' : e); continue; }
                    avanca(L);
                    tdy13_s_utf8(&v, ch);
                }
            }
            valor = v.p ? v.p : tdy13_strdup("");
            if (!literal && valor && aspa) {          /* tira o espaço das pontas */
                char *a = valor;
                while (*a == ' ') a++;
                size_t k = strlen(a);
                while (k && a[k - 1] == ' ') k--;
                memmove(valor, a, k);
                valor[k] = 0;
            }
        }
        if (!nome.p) { tdy13_free(valor); continue; }
        tdy13_attr *velho = tdy13_attr_acha(n, nome.p);
        if (velho) atributo_repetido(L, n, velho, nome.p, valor, aspa);
        else {
            tdy13_attr *a = tdy13_malloc(sizeof *a);
            memset(a, 0, sizeof *a);
            a->nome = nome.p;
            nome.p = 0;
            a->valor = valor;
            a->aspa = aspa;
            a->def = L->xml ? 0 : tdy13_atributo_nome(a->nome, strlen(a->nome));
            tdy13_attr **pp = &n->attrs;
            while (*pp) pp = &(*pp)->prox;
            *pp = a;
            if (!L->xml) {
                if (!a->def && strncmp(a->nome, "xmlns:", 6) && strncmp(a->nome, "xml:", 4))
                    tdy13_relata(L->d, TidyWarning, L->linha, L->col, "<%s> unknown attribute \"%s\"", nm(n), a->nome);
                else if (a->def && (a->def->versoes & V_PROP)) {
                    tdy13_relata(L->d, TidyWarning, L->linha, L->col, "<%s> proprietary attribute \"%s\"", nm(n), a->nome);
                } else if (a->def) L->d->versoes &= a->def->versoes;
            }
        }
        tdy13_free(nome.p);
    }
}

/* ---- conteúdo cru (script, style, xmp...) até </nome> */
static void conteudo_cru(lex *L, tdy13_no *n, int rcdata) {
    tdy13_str t = {0};
    uint li = L->linha, co = L->col;
    size_t k = strlen(n->nome);
    for (;;) {
        unsigned c = at(L, 0);
        if (!c) { tdy13_relata(L->d, TidyWarning, L->linha, L->col, "missing </%s>", n->nome); break; }
        if (c == '<' && at(L, 1) == '/') {
            int ok = 1;
            for (size_t j = 0; j < k; j++) {
                unsigned x = at(L, 2 + j);
                if (x > 127 || tolower((int)x) != tolower((unsigned char)n->nome[j])) { ok = 0; break; }
            }
            if (ok && !nomec(at(L, 2 + k))) {
                for (size_t j = 0; j < 2 + k; j++) avanca(L);
                while (at(L, 0) && at(L, 0) != '>') avanca(L);
                if (at(L, 0) == '>') avanca(L);
                break;
            }
        }
        if (rcdata && c == '&') { unsigned e = entidade(L, 0); tdy13_s_utf8(&t, e); continue; }
        avanca(L);
        tdy13_s_utf8(&t, c);
    }
    if (t.n) {
        tdy13_no *x = tdy13_no_novo(TidyNode_Text);
        x->texto = t.p;
        x->ntexto = t.n;
        x->linha = li;
        x->coluna = co;
        tdy13_no_anexa(n, x);
    }
}

/* ================================================================ início de etiqueta (HTML) */
static int e_lista(int id) { return id == TidyTag_UL || id == TidyTag_OL || id == TidyTag_DIR || id == TidyTag_MENU; }
static void move_para_head(lex *L, tdy13_no *n) {
    garante_head(L);
    if (L->body) tdy13_relata(L->d, TidyWarning, n->linha, n->coluna, "<%s> isn't allowed in <body> elements", nm(n));
    tdy13_no_anexa(L->head, n);
}
static void inicio_html(lex *L, tdy13_no *n, int auto_fecha) {
    tdy13_doc *d = L->d;
    const tdy13_etiqueta *t = n->def;
    int id = t->id;
    int vazio = (t->modelo & M_VAZIA) != 0;
    if (id != TidyTag_HTML) doctype_ausente(L);
    if (!(t->versoes & V_PROP)) d->versoes &= t->versoes;
    else if (!(t->modelo & M_NOVA)) d->versoes &= 0;             /* proprietária: nenhuma versão do W3C */
    if (auto_fecha && !(t->modelo & M_VAZIA)) {                   /* <p/> no HTML vira <p></p> */
        if (!cfg(d, TidyXmlTags)) n->tipo = TidyNode_Start;
    }
    switch (id) {
    case TidyTag_HTML:
        if (L->html) {
            tdy13_relata(d, TidyWarning, n->linha, n->coluna, "discarding unexpected <html>");
            for (tdy13_attr *a = n->attrs; a; a = a->prox) if (!tdy13_attr_acha(L->html, a->nome)) tdy13_attr_poe(L->html, a->nome, a->valor);
            tdy13_no_libera(n);
            return;
        }
        L->html = n;
        tdy13_no_anexa(L->raiz, n);
        L->npilha = 0;
        empilha(L, n);
        return;
    case TidyTag_HEAD:
        garante_html(L);
        if (L->head || L->body || L->frameset) {
            if (!L->head || L->head->implicito == 0 || L->body)
                tdy13_relata(d, TidyWarning, n->linha, n->coluna, "discarding unexpected <head>");
            tdy13_no_libera(n);
            return;
        }
        L->head = n;
        tdy13_no_anexa(L->html, n);
        desempilha_ate(L, 1);
        empilha(L, n);
        return;
    case TidyTag_BODY:
        if (L->body) {
            tdy13_relata(d, TidyWarning, n->linha, n->coluna, "discarding unexpected <body>");
            for (tdy13_attr *a = n->attrs; a; a = a->prox) if (!tdy13_attr_acha(L->body, a->nome)) tdy13_attr_poe(L->body, a->nome, a->valor);
            tdy13_no_libera(n);
            return;
        }
        garante_head(L);
        fecha_head(L);
        if (L->frameset) {                     /* body dentro do frameset: vai no noframes */
            int k = indice(L, TidyTag_NOFRAMES, 0);
            if (k < 0) {
                tdy13_no *nf = tdy13_no_elem(d, "noframes");
                tdy13_no_anexa(L->frameset, nf);
                empilha(L, nf);
            }
            L->body = n;
            insere(L, n);
            empilha(L, n);
            return;
        }
        L->body = n;
        tdy13_no_anexa(L->html, n);
        desempilha_ate(L, 1);
        empilha(L, n);
        return;
    case TidyTag_FRAMESET:
        garante_head(L);
        fecha_head(L);
        if (L->body && !L->frameset) {
            tdy13_relata(d, TidyWarning, n->linha, n->coluna, "<frameset> isn't allowed in <body> elements");
            tdy13_no_libera(n);
            return;
        }
        if (!L->frameset) { L->frameset = n; tdy13_no_anexa(L->html, n); desempilha_ate(L, 1); empilha(L, n); return; }
        {
            int k = indice(L, TidyTag_FRAMESET, 0);
            if (k >= 0) desempilha_ate(L, k + 1);
            insere(L, n);
            empilha(L, n);
        }
        return;
    case TidyTag_FRAME:
        if (!L->frameset || L->body) {
            tdy13_relata(d, TidyWarning, n->linha, n->coluna, "discarding unexpected <frame>");
            tdy13_no_libera(n);
            return;
        }
        { int k = indice(L, TidyTag_FRAMESET, 0); if (k >= 0) desempilha_ate(L, k + 1); }
        insere(L, n);
        return;
    case TidyTag_NOFRAMES:
        if (L->frameset && !L->body) {
            int k = indice(L, TidyTag_FRAMESET, 0);
            if (k >= 0) desempilha_ate(L, k + 1);
            insere(L, n);
            empilha(L, n);
            return;
        }
        break;
    }
    /* fase do head */
    if (!L->body && !L->frameset) {
        if ((t->modelo & M_CABECA) && !L->fim_head) {
            garante_head(L);
            if (topo(L) != L->head) { desempilha_ate(L, 1); empilha(L, L->head); }
            tdy13_no_anexa(L->head, n);
            if (t->modelo & (M_CRU | M_RCDATA)) conteudo_cru(L, n, (t->modelo & M_RCDATA) != 0);
            else if (!vazio && id == TidyTag_OBJECT) { empilha(L, n); }
            return;
        }
        garante_body(L);
    }
    if (L->frameset && !L->body) {
        tdy13_relata(d, TidyWarning, n->linha, n->coluna, "<%s> isn't allowed in <frameset> elements", nm(n));
        tdy13_no_libera(n);
        return;
    }
    /* elementos do head no body */
    if (id == TidyTag_TITLE || id == TidyTag_META || id == TidyTag_LINK || id == TidyTag_BASE) {
        if (id == TidyTag_TITLE && tdy13_acha_filho(L->head, TidyTag_TITLE)) {
            tdy13_relata(d, TidyWarning, n->linha, n->coluna, "too many title elements in <head>");
            conteudo_cru(L, n, 1);
            tdy13_no_libera(n);
            return;
        }
        move_para_head(L, n);
        if (id == TidyTag_TITLE) conteudo_cru(L, n, 1);
        return;
    }
    if (id == TidyTag_STYLE) {                 /* style no body: vai para o head */
        move_para_head(L, n);
        conteudo_cru(L, n, 0);
        return;
    }
    /* fechamentos implícitos */
    int ptopo = id_de(topo(L));
    if (em_tabela(L) && !(t->modelo & (M_TABELA | M_GRUPO | M_LINHA | M_CELULA)) && id != TidyTag_FORM
        && id != TidyTag_SCRIPT && id != TidyTag_INPUT) celula_implicita(L);
    if (t->modelo & M_ITEM) {                  /* li */
        int k;
        for (k = L->npilha - 1; k >= 0; k--) {
            int x = id_de(L->pilha[k]);
            if (x == TidyTag_LI || e_lista(x) || x == TidyTag_TD || x == TidyTag_TH || x == TidyTag_BODY || x == TidyTag_DIV) break;
        }
        if (k >= 0 && id_de(L->pilha[k]) == TidyTag_LI) {
            fecha_acima(L, k + 1, "li", 0, 0);
            desempilha_ate(L, k);
        } else if (k < 0 || !e_lista(id_de(L->pilha[k]))) {
            while (L->npilha && !aceita_bloco(topo(L))) fecha_acima(L, L->npilha - 1, "li", 0, 1);
            tdy13_relata(d, TidyWarning, n->linha, n->coluna, "missing <ul>");
            tdy13_no *ul = tdy13_no_elem(d, "ul");
            if (cfg(d, TidyDecorateInferredUL)) tdy13_attr_poe(ul, "style", "list-style: none");
            insere(L, ul);
            empilha(L, ul);
        } else fecha_acima(L, k + 1, "li", 0, 0);
    } else if (t->modelo & M_DEFITEM) {        /* dt, dd */
        int k;
        for (k = L->npilha - 1; k >= 0; k--) {
            int x = id_de(L->pilha[k]);
            if (x == TidyTag_DT || x == TidyTag_DD || x == TidyTag_DL || x == TidyTag_BODY || x == TidyTag_TD) break;
        }
        if (k >= 0 && (id_de(L->pilha[k]) == TidyTag_DT || id_de(L->pilha[k]) == TidyTag_DD)) {
            fecha_acima(L, k + 1, nm(n), 0, 0);
            desempilha_ate(L, k);
        } else if (k < 0 || id_de(L->pilha[k]) != TidyTag_DL) {
            while (L->npilha && !aceita_bloco(topo(L))) fecha_acima(L, L->npilha - 1, nm(n), 0, 1);
            tdy13_relata(d, TidyWarning, n->linha, n->coluna, "missing <dl>");
            tdy13_no *dl = tdy13_no_elem(d, "dl");
            insere(L, dl);
            empilha(L, dl);
        } else fecha_acima(L, k + 1, nm(n), 0, 0);
    } else if (id == TidyTag_OPTION || id == TidyTag_OPTGROUP) {
        int k = indice(L, TidyTag_OPTION, 0);
        int s = indice(L, TidyTag_SELECT, 0);
        if (k >= 0 && k > s) desempilha_ate(L, k);
        if (id == TidyTag_OPTGROUP) { int g = indice(L, TidyTag_OPTGROUP, 0); if (g >= 0 && g > s) desempilha_ate(L, g); }
        if (s < 0) {
            tdy13_relata(d, TidyWarning, n->linha, n->coluna, "discarding unexpected <%s>", nm(n));
            tdy13_no_libera(n);
            return;
        }
    } else if (t->modelo & (M_CELULA | M_LINHA | M_GRUPO) || id == TidyTag_CAPTION || id == TidyTag_COL
               || id == TidyTag_COLGROUP) {
        int tb = indice(L, TidyTag_TABLE, 0);
        if (tb < 0) {
            tdy13_relata(d, TidyWarning, n->linha, n->coluna, "discarding unexpected <%s>", nm(n));
            tdy13_no_libera(n);
            return;
        }
        if (t->modelo & M_CELULA) {
            int k;
            for (k = L->npilha - 1; k > tb; k--) if (id_de(L->pilha[k]) == TidyTag_TR) break;
            if (k > tb) fecha_acima(L, k + 1, nm(n), 0, 0);
            else {
                int g;
                for (g = L->npilha - 1; g > tb; g--) if (mod(L->pilha[g]) & M_GRUPO) break;
                desempilha_ate(L, (g > tb ? g : tb) + 1);
                tdy13_relata(d, TidyWarning, n->linha, n->coluna, "missing <tr>");
                tdy13_no *tr = tdy13_no_elem(d, "tr");
                insere(L, tr);
                empilha(L, tr);
            }
        } else if (t->modelo & M_LINHA) {
            int g;
            for (g = L->npilha - 1; g > tb; g--) if (mod(L->pilha[g]) & M_GRUPO) break;
            fecha_acima(L, (g > tb ? g : tb) + 1, nm(n), 0, 0);
        } else fecha_acima(L, tb + 1, nm(n), 0, 0);
    } else if (e_bloco(t) || id == TidyTag_HR || id == TidyTag_TABLE) {
        /* bloco: fecha o p e os inline abertos */
        while (L->npilha > 1 && !aceita_bloco(topo(L))) {
            tdy13_no *x = topo(L);
            if (!(id_de(x) == TidyTag_P) && !(mod(x) & M_INLINE) && !(mod(x) & M_TITULO) && id_de(x) != TidyTag_PRE
                && id_de(x) != TidyTag_ADDRESS && id_de(x) != TidyTag_DT && id_de(x) != TidyTag_CAPTION) break;
            fecha_acima(L, L->npilha - 1, nm(n), 0, 1);
        }
        if (id == TidyTag_FORM && indice(L, TidyTag_FORM, 0) >= 0) {
            tdy13_relata(d, TidyWarning, n->linha, n->coluna, "nested <form> elements are not allowed; discarding <form>");
            tdy13_no_libera(n);
            return;
        }
    } else {
        (void)ptopo;
        if (id == TidyTag_A) {
            int k = indice(L, TidyTag_A, 1);
            if (k >= 0) { fecha_acima(L, k + 1, "a", 0, 0); tdy13_relata(d, TidyWarning, n->linha, n->coluna, "missing </a> before <a>"); desempilha_ate(L, k); }
        } else if (formatacao(n) && id_de(topo(L)) == id && !n->attrs)
            tdy13_relata(d, TidyWarning, n->linha, n->coluna, "nested emphasis <%s>", nm(n));
        if (id_de(topo(L)) == TidyTag_UL || id_de(topo(L)) == TidyTag_OL) {
            tdy13_relata(d, TidyWarning, n->linha, n->coluna, "missing <li>");
            tdy13_no *li = tdy13_no_elem(d, "li");
            insere(L, li);
            empilha(L, li);
        }
        reabre(L);
    }
    insere(L, n);
    if (n->tipo == TidyNode_StartEnd || (t->modelo & M_VAZIA)) { n->tipo = TidyNode_StartEnd; return; }
    if (t->modelo & (M_CRU | M_RCDATA)) {
        conteudo_cru(L, n, (t->modelo & M_RCDATA) != 0);
        return;
    }
    empilha(L, n);
}

/* ================================================================ fim de etiqueta (HTML) */
static void fim_html(lex *L, const char *nome, const tdy13_etiqueta *t, uint li, uint co) {
    tdy13_doc *d = L->d;
    if (!t) { tdy13_relata(d, TidyWarning, li, co, "discarding unexpected </%s>", nome); return; }
    int id = t->id;
    if (id == TidyTag_HTML || id == TidyTag_BODY) return;      /* fechados no fim do documento */
    if (id == TidyTag_HEAD) { if (L->head && !L->body) fecha_head(L); return; }
    /* </b> dentro de <i> aberto depois do <b>: o tidy fecha o <i> no lugar e o <b> continua */
    if (formatacao(&(tdy13_no){.def = t}) && L->npilha && formatacao(topo(L)) && id_de(topo(L)) != id
        && indice(L, id, 1) >= 0) {
        tdy13_relata(d, TidyWarning, li, co, "replacing unexpected %s by </%s>", nome, nome);
        L->npilha--;
        return;
    }
    int k = indice(L, id, (t->modelo & (M_TABELA | M_GRUPO | M_LINHA | M_CELULA)) == 0 && id != TidyTag_TABLE);
    if (id == TidyTag_TABLE || (t->modelo & (M_GRUPO | M_LINHA | M_CELULA)) || id == TidyTag_CAPTION) k = indice(L, id, 0);
    if (k >= 0) {
        while (L->npilha > k + 1) {
            tdy13_no *x = topo(L);
            if (!x->implicito) avisa_falta(L, x, nome, 1);
            L->npilha--;
        }
        L->npilha = k;
        return;
    }
    for (int j = 0; j < L->nreabrir; j++)
        if (id_de(L->reabrir[j]) == id) {
            memmove(&L->reabrir[j], &L->reabrir[j + 1], (size_t)(L->nreabrir - j - 1) * sizeof L->reabrir[0]);
            L->nreabrir--;
            return;
        }
    if (id == TidyTag_P) {
        tdy13_relata(d, TidyWarning, li, co, "discarding unexpected </p>");
        return;
    }
    tdy13_relata(d, TidyWarning, li, co, "discarding unexpected </%s>", nome);
}

/* ================================================================ XML genérico */
static void inicio_xml(lex *L, tdy13_no *n) {
    insere(L, n);
    if (n->tipo == TidyNode_Start) empilha(L, n);
}
static void fim_xml(lex *L, const char *nome, uint li, uint co) {
    for (int k = L->npilha - 1; k >= 0; k--)
        if (!strcmp(L->pilha[k]->nome, nome)) {
            while (L->npilha > k + 1) {
                tdy13_relata(L->d, TidyWarning, li, co, "missing </%s> before </%s>", nm(topo(L)), nome);
                L->npilha--;
            }
            L->npilha = k;
            return;
        }
    tdy13_relata(L->d, TidyWarning, li, co, "discarding unexpected </%s>", nome);
}

/* ================================================================ laço principal */
static void le_ate(lex *L, tdy13_str *t, const char *fim) {
    size_t k = strlen(fim);
    while (at(L, 0)) {
        int ok = 1;
        for (size_t j = 0; j < k; j++) if (at(L, j) != (unsigned char)fim[j]) { ok = 0; break; }
        if (ok) { for (size_t j = 0; j < k; j++) avanca(L); return; }
        tdy13_s_utf8(t, avanca(L));
    }
}
static void doctype(lex *L, tdy13_str *t, uint li, uint co) {
    tdy13_doc *d = L->d;
    if (L->viu_conteudo || L->html) {
        tdy13_relata(d, TidyWarning, li, co, "<!DOCTYPE> isn't allowed after elements");
        return;
    }
    if (d->tem_doctype) { tdy13_relata(d, TidyWarning, li, co, "discarding unexpected <!DOCTYPE>"); return; }
    d->tem_doctype = 1;
    /* "html PUBLIC "fpi" "si"" */
    const char *p = t->p ? t->p : "";
    const char *q = strchr(p, '"');
    if (!q) q = strchr(p, '\'');
    if (q) {
        char aspa = *q;
        const char *e = strchr(q + 1, aspa);
        if (e) {
            d->fpi_dado = tdy13_strndup(q + 1, (size_t)(e - q - 1));
            const tdy13_doctype *dt = tdy13_doctype_fpi(d->fpi_dado);
            if (dt) d->doctype_dado = dt->vers;
            if (dt && (dt->vers & (V_X10S | V_X10T | V_X10F | V_X11))) d->xhtml_entrada = 1;
        }
    }
    tdy13_no *n = tdy13_no_novo(TidyNode_DocType);
    n->texto = t->p ? t->p : tdy13_strdup("");
    n->ntexto = t->n;
    t->p = 0; t->n = t->cap = 0;
    n->linha = li;
    n->coluna = co;
    tdy13_no_anexa(L->raiz, n);
}
static void le_documento(lex *L) {
    tdy13_doc *d = L->d;
    tdy13_str t = {0};
    uint tli = 1, tco = 1;
#define DESPEJA() do { if (t.n) texto(L, &t, tli, tco); t.n = 0; if (t.p) t.p[0] = 0; } while (0)
    while (at(L, 0)) {
        unsigned c = at(L, 0);
        uint li = L->linha, co = L->col;
        if (c == '<') {
            unsigned c1 = at(L, 1);
            if (c1 == '!' && at(L, 2) == '-' && at(L, 3) == '-') {
                DESPEJA();
                for (int k = 0; k < 4; k++) avanca(L);
                tdy13_str s = {0};
                int duplos = 0;
                while (at(L, 0)) {
                    if (at(L, 0) == '-' && at(L, 1) == '-') {
                        size_t k = 2;
                        while (at(L, k) == '-') k++;
                        size_t j = k;
                        while (espaco(at(L, j))) j++;
                        if (at(L, j) == '>') {
                            for (size_t x = 2; x < k; x++) tdy13_s_putc(&s, '-');
                            for (size_t x = 0; x <= j; x++) avanca(L);
                            break;
                        }
                        duplos = 1;
                        for (size_t x = 0; x < k; x++) { avanca(L); tdy13_s_putc(&s, cfg(d, TidyFixComments) ? '=' : '-'); }
                        if (!cfg(d, TidyFixComments)) continue;
                        continue;
                    }
                    tdy13_s_utf8(&s, avanca(L));
                }
                if (duplos) tdy13_relata(d, TidyWarning, li, co, "adjacent hyphens within comment");
                if (!at(L, 0) && !s.p) tdy13_s_puts(&s, "");
                especial(L, TidyNode_Comment, &s, li, co);
                continue;
            }
            if (c1 == '!' && casa(L, "<![CDATA[")) {
                DESPEJA();
                for (int k = 0; k < 9; k++) avanca(L);
                tdy13_str s = {0};
                le_ate(L, &s, "]]>");
                especial(L, TidyNode_CDATA, &s, li, co);
                continue;
            }
            if (c1 == '!' && at(L, 2) == '[') {
                DESPEJA();
                for (int k = 0; k < 3; k++) avanca(L);
                tdy13_str s = {0};
                le_ate(L, &s, "]>");
                especial(L, TidyNode_Section, &s, li, co);
                continue;
            }
            if (c1 == '!' && casa(L, "<!doctype")) {
                DESPEJA();
                for (int k = 0; k < 9; k++) avanca(L);
                while (espaco(at(L, 0))) avanca(L);
                tdy13_str s = {0};
                while (at(L, 0) && at(L, 0) != '>') {
                    unsigned x = avanca(L);
                    if (x == '\n' || x == '\t') x = ' ';
                    if (x == ' ' && s.n && s.p[s.n - 1] == ' ') continue;
                    tdy13_s_utf8(&s, x);
                }
                if (at(L, 0) == '>') avanca(L);
                while (s.n && s.p[s.n - 1] == ' ') s.p[--s.n] = 0;
                doctype(L, &s, li, co);
                tdy13_s_free(&s);
                continue;
            }
            if (c1 == '!') {                 /* <!...> desconhecido: some */
                DESPEJA();
                while (at(L, 0) && at(L, 0) != '>') avanca(L);
                if (at(L, 0)) avanca(L);
                tdy13_relata(d, TidyWarning, li, co, "<!...> is not recognized markup; discarding it");
                continue;
            }
            if (c1 == '?') {
                DESPEJA();
                avanca(L); avanca(L);
                tdy13_str s = {0};
                if (casa(L, "php")) { le_ate(L, &s, "?>"); especial(L, TidyNode_Php, &s, li, co); continue; }
                int xmldecl = casa(L, "xml") && espaco(at(L, 3));
                if (xmldecl || L->xml || cfg(d, TidyXmlPIs)) le_ate(L, &s, "?>");
                else le_ate(L, &s, ">");
                if (xmldecl && !L->viu_conteudo && !L->html) { especial(L, TidyNode_XmlDecl, &s, li, co); d->xml_entrada |= L->xml; }
                else especial(L, TidyNode_ProcIns, &s, li, co);
                continue;
            }
            if (c1 == '%') {
                DESPEJA();
                avanca(L); avanca(L);
                tdy13_str s = {0};
                le_ate(L, &s, "%>");
                especial(L, TidyNode_Asp, &s, li, co);
                continue;
            }
            if (c1 == '#') {
                DESPEJA();
                avanca(L); avanca(L);
                tdy13_str s = {0};
                le_ate(L, &s, "#>");
                especial(L, TidyNode_Jste, &s, li, co);
                continue;
            }
            if (c1 == '/' && letra(at(L, 2))) {
                DESPEJA();
                avanca(L); avanca(L);
                tdy13_str nome = {0};
                while (nomec(at(L, 0))) {
                    unsigned x = avanca(L);
                    tdy13_s_utf8(&nome, L->xml ? x : (x < 128 ? (unsigned)tolower((int)x) : x));
                }
                while (at(L, 0) && at(L, 0) != '>' && at(L, 0) != '<') avanca(L);
                if (at(L, 0) == '>') avanca(L);
                if (L->xml) fim_xml(L, nome.p, li, co);
                else fim_html(L, nome.p, tdy13_def_de(d, nome.p, nome.n), li, co);
                tdy13_s_free(&nome);
                continue;
            }
            if (letra(c1)) {
                DESPEJA();
                avanca(L);
                tdy13_str nome = {0};
                while (nomec(at(L, 0))) {
                    unsigned x = avanca(L);
                    tdy13_s_utf8(&nome, L->xml ? x : (x < 128 ? (unsigned)tolower((int)x) : x));
                }
                tdy13_no *n = tdy13_no_novo(TidyNode_Start);
                n->nome = nome.p;
                n->linha = li;
                n->coluna = co;
                n->def = L->xml ? 0 : tdy13_def_de(d, nome.p, nome.n);
                int af;
                le_atributos(L, n, &af);
                if (af) { n->tipo = TidyNode_StartEnd; n->barra = 1; }
                if (L->xml) { inicio_xml(L, n); continue; }
                if (!n->def) {
                    if (strchr(n->nome, ':')) {          /* o:p, w:... do Word: ficam até a limpeza */
                        n->def = 0;
                        insere(L, n);
                        if (n->tipo == TidyNode_Start) empilha(L, n);
                        continue;
                    }
                    tdy13_relata(d, TidyError, li, co, "<%s> is not recognized!", n->nome);
                    tdy13_relata(d, TidyWarning, li, co, "discarding unexpected <%s>", n->nome);
                    tdy13_no_libera(n);
                    continue;
                }
                if (n->def->id == TidyTag_UNKNOWN && (n->def->modelo & M_NOVA))
                    tdy13_relata(d, TidyWarning, li, co, "<%s> is not approved by W3C", n->nome);
                if (n->tipo == TidyNode_StartEnd && !(n->def->modelo & M_VAZIA)) n->tipo = TidyNode_Start;
                if (n->def->modelo & M_VAZIA) n->tipo = TidyNode_StartEnd;
                if (n->def->id == TidyTag_HTML && tdy13_attr_acha(n, "xmlns")) d->xhtml_entrada = 1;
                inicio_html(L, n, af);
                if (n->tipo == TidyNode_Start && (n->def->modelo & M_PRE) && topo(L) == n && at(L, 0) == '\n') avanca(L);
                continue;
            }
            /* < solto: é texto */
        }
        if (!t.n) { tli = li; tco = co; }
        if (c == '&') { unsigned e = entidade(L, 0); tdy13_s_utf8(&t, e); continue; }
        avanca(L);
        if (!L->xml && !preserva(L) && espaco(c)) {
            if (t.n && t.p[t.n - 1] == ' ') continue;
            c = ' ';
        }
        tdy13_s_utf8(&t, c);
    }
    DESPEJA();
    tdy13_s_free(&t);
#undef DESPEJA
}

/* etiqueta conhecida ou declarada (new-*-tags) */
const tdy13_etiqueta *tdy13_def_de(tdy13_doc *d, const char *nome, size_t n) {
    const tdy13_etiqueta *t = tdy13_etiqueta_nome(nome, n);
    if (t) return t;
    int k = 0;
    for (tdy13_decl *x = d->decl; x; x = x->prox, k++) {
        if (strlen(x->nome) != n || tdy13_ncasecmp(x->nome, nome, n)) continue;
        if (!d->decl_defs) {
            int total = 0;
            for (tdy13_decl *y = d->decl; y; y = y->prox) total++;
            d->decl_defs = tdy13_malloc((size_t)total * sizeof *d->decl_defs);
            d->ndecl_defs = total;
            int j = 0;
            for (tdy13_decl *y = d->decl; y; y = y->prox, j++) {
                tdy13_etiqueta *e = &d->decl_defs[j];
                e->nome = y->nome;
                e->id = TidyTag_UNKNOWN;
                e->versoes = V_PROP;
                e->modelo = M_NOVA | (y->opt == TidyBlockTags ? M_BLOCO : y->opt == TidyEmptyTags ? M_VAZIA | M_INLINE
                                     : y->opt == TidyPreTags ? M_BLOCO | M_PRE : M_INLINE);
            }
        }
        if (k < d->ndecl_defs) return &d->decl_defs[k];
    }
    return 0;
}

/* tira os espaços nas bordas dos blocos e os textos só de espaço entre blocos */
static int bloco_imp(const tdy13_no *n) {
    unsigned m = mod(n);
    if (!n->def) return 0;
    if (m & (M_BLOCO | M_LISTA | M_DEFL | M_TABELA | M_GRUPO | M_LINHA | M_CELULA | M_ITEM | M_DEFITEM | M_HTML | M_QUADROS))
        return !(m & M_INLINE) || (m & M_BLOCO);
    if (m & M_CABECA) return n->pai && tdy13_e(n->pai, TidyTag_HEAD);
    return n->def->id == TidyTag_OPTION || n->def->id == TidyTag_OPTGROUP;
}
static void normaliza(tdy13_no *p) {
    if (!p->def && p->tipo != TidyNode_Root) { for (tdy13_no *f = p->filho; f; f = f->prox) normaliza(f); return; }
    if (mod(p) & (M_PRE | M_CRU | M_RCDATA)) return;
    for (tdy13_no *f = p->filho, *prox; f; f = prox) {
        prox = f->prox;
        if (f->tipo == TidyNode_Text) {
            int ini = !f->ant || bloco_imp(f->ant) || (f->ant->tipo == TidyNode_StartEnd && tdy13_e(f->ant, TidyTag_BR));
            int fim = !f->prox || bloco_imp(f->prox);
            int antes_br = f->prox && f->prox->tipo == TidyNode_StartEnd && tdy13_e(f->prox, TidyTag_BR);
            if (p->tipo == TidyNode_Root || !bloco_imp(p)) ini = fim = 0;     /* dentro de inline o espaço fica */
            fim |= antes_br;
            if (f->ant && f->ant->tipo == TidyNode_StartEnd && tdy13_e(f->ant, TidyTag_BR)) ini = 1;
            size_t a = 0, b = f->ntexto;
            if (ini) while (a < b && f->texto[a] == ' ') a++;
            if (fim) while (b > a && f->texto[b - 1] == ' ') b--;
            if (a == b) { tdy13_no_remove(f); tdy13_no_libera(f); continue; }
            if (a || b != f->ntexto) {
                memmove(f->texto, f->texto + a, b - a);
                f->ntexto = b - a;
                f->texto[f->ntexto] = 0;
            }
        } else normaliza(f);
    }
    /* espaço antes do fechamento de um inline que fecha um bloco: "<b>x </b></p>" */
    tdy13_no *u = p->ultimo;
    if (u && bloco_imp(p) && !bloco_imp(u) && u->tipo == TidyNode_Start) {
        tdy13_no *x = u;
        while (x && x->ultimo && x->ultimo->tipo != TidyNode_Text) x = x->ultimo;
        if (x && x->ultimo && x->ultimo->tipo == TidyNode_Text) {
            tdy13_no *t = x->ultimo;
            while (t->ntexto && t->texto[t->ntexto - 1] == ' ') t->texto[--t->ntexto] = 0;
        }
    }
}

/* atributos obrigatórios: o tidy confere depois de montar a árvore, na ordem do documento */
static void verifica(tdy13_doc *d, tdy13_no *raiz) {
    for (tdy13_no *n = raiz; n; ) {
        if ((n->tipo == TidyNode_Start || n->tipo == TidyNode_StartEnd) && n->def) {
            int id = n->def->id;
            /* como o tidy de 2006, sem opção: o name de a, map, img, form, frame, iframe e applet ganha um id igual */
            if ((id == TidyTag_A || id == TidyTag_MAP || id == TidyTag_IMG || id == TidyTag_FORM
                                            || id == TidyTag_FRAME || id == TidyTag_IFRAME || id == TidyTag_APPLET)) {
                tdy13_attr *nm_ = tdy13_attr_acha(n, "name");
                if (nm_ && nm_->valor && !tdy13_attr_acha(n, "id")) {
                    tdy13_attr_poe(n, "id", nm_->valor);
                    d->versoes &= ~(V_H20 | V_H32);
                }
            }
            /* no Strict, body, blockquote, form e noscript só aceitam blocos */
            if (id == TidyTag_BODY || id == TidyTag_BLOCKQUOTE || id == TidyTag_FORM || id == TidyTag_NOSCRIPT)
                for (tdy13_no *f = n->filho; f; f = f->prox) {
                    int solto = f->tipo == TidyNode_Text && f->ntexto;
                    if ((f->tipo == TidyNode_Start || f->tipo == TidyNode_StartEnd) && f->def
                        && (f->def->modelo & M_INLINE) && !(f->def->modelo & M_BLOCO)
                        && f->def->id != TidyTag_SCRIPT && f->def->id != TidyTag_INS && f->def->id != TidyTag_DEL)
                        solto = 1;
                    if (solto) { d->versoes &= ~V_STRICT; break; }
                }
            if (id == TidyTag_IMG && !tdy13_attr_acha(n, "alt")) {
                if (cfgs(d, TidyAltText)) tdy13_attr_poe(n, "alt", cfgs(d, TidyAltText));
                d->faltou_alt = 1;
                if (!cfg(d, TidyAccessibilityCheckLevel))     /* com acessibilidade, o aviso sai no [1.1.1.1] */
                    tdy13_relata(d, TidyWarning, n->linha, n->coluna, "<img> lacks \"alt\" attribute");
                d->versoes &= ~V_HTML4;                    /* o alt é obrigatório no HTML 4 e no XHTML */
            }
            if (id == TidyTag_IMG && !tdy13_attr_acha(n, "src"))
                tdy13_relata(d, TidyWarning, n->linha, n->coluna, "<img> lacks \"src\" attribute");
            if (id == TidyTag_AREA && !tdy13_attr_acha(n, "alt")) d->versoes &= ~V_HTML4;
            if (id == TidyTag_FORM && !tdy13_attr_acha(n, "action"))
                tdy13_relata(d, TidyWarning, n->linha, n->coluna, "<form> lacks \"action\" attribute");
            if (id == TidyTag_SCRIPT && !tdy13_attr_acha(n, "type")) {
                tdy13_relata(d, TidyWarning, n->linha, n->coluna, "<script> inserting \"type\" attribute");
                tdy13_attr_poe(n, "type", "text/javascript");
            }
            if (id == TidyTag_STYLE && !tdy13_attr_acha(n, "type")) {
                tdy13_relata(d, TidyWarning, n->linha, n->coluna, "<style> inserting \"type\" attribute");
                tdy13_attr_poe(n, "type", "text/css");
            }
            if (id == TidyTag_TABLE && !tdy13_attr_acha(n, "summary") && !(d->doctype_dado & (V_H20 | V_H32)))
                tdy13_relata(d, TidyWarning, n->linha, n->coluna, "<table> lacks \"summary\" attribute");
        }
        if (n->filho) { n = n->filho; continue; }
        while (n && n != raiz && !n->prox) n = n->pai;
        if (!n || n == raiz) break;
        n = n->prox;
    }
}

int tdy13_le(tdy13_doc *d, TidyInputSource *src) {
    unsigned char *bytes;
    size_t nb;
    le_bytes(src, &bytes, &nb);
    lex L;
    memset(&L, 0, sizeof L);
    L.d = d;
    L.linha = L.col = 1;
    L.xml = cfg(d, TidyXmlTags) != 0;
    d->xml_entrada = L.xml;
    d->versoes = V_TODAS;
    decodifica(&L, bytes, nb, (int)cfg(d, TidyInCharEncoding));
    tdy13_free(bytes);
    L.raiz = tdy13_no_novo(TidyNode_Root);
    d->raiz = L.raiz;
    le_documento(&L);
    if (!L.xml) {
        /* fechamentos que faltam no fim */
        while (L.npilha > 0) {
            tdy13_no *x = topo(&L);
            int id = id_de(x);
            if (id != TidyTag_HTML && id != TidyTag_BODY && id != TidyTag_HEAD) avisa_falta(&L, x, 0, 0);
            L.npilha--;
        }
        for (int j = 0; j < L.nreabrir; j++) tdy13_relata(d, TidyWarning, L.linha, L.col, "missing </%s>", nm(L.reabrir[j]));
        garante_head(&L);
        if (!L.body && !L.frameset) {
            L.body = tdy13_no_elem(d, "body");
            tdy13_no_anexa(L.html, L.body);
        }
        if (!tdy13_acha_filho(L.head, TidyTag_TITLE)) {
            tdy13_relata(d, TidyWarning, 1, 1, "inserting missing 'title' element");
            tdy13_no *t = tdy13_no_elem(d, "title");
            tdy13_no_anexa(L.head, t);
        }
        verifica(d, L.raiz);
        if (L.frameset) d->versoes &= V_FRAMES | V_PROP;
        else d->versoes &= ~V_FRAMES;
        normaliza(L.raiz);
    } else {
        while (L.npilha > 0) {
            tdy13_relata(d, TidyWarning, L.linha, L.col, "missing </%s>", nm(topo(&L)));
            L.npilha--;
        }
        int temhtml = 0;
        for (tdy13_no *f = L.raiz->filho; f; f = f->prox)
            if (f->tipo == TidyNode_Start && f->nome && !tdy13_casecmp(f->nome, "html")) temhtml = 1;
        d->xml_entrada = !temhtml;
    }
    tdy13_free(L.pilha);
    tdy13_free(L.cp);
    tdy13_free(L.avc);
    return tdy13_status(d);
}
