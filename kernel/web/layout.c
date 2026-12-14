/* mOS — Horizonte: geração de caixas, layout (blocos, linhas, tabelas), pintura e teste de clique */
#include "web.h"
#include "apps.h"

typedef struct {
    doc_t *d;
    struct box *fh_box;   /* item flex com tamanho principal definido durante o refazer (height em % dos filhos) */
    int fh;
    arena_t *a;
    item_t *it;
    int ni, ci;
    frag_t *fr;
    int nf, cf;
    line_t *ln;
    int nl, cl;
    u32 cur_bg;
    int depth;
    box_t **abs;            /* caixas fora do fluxo esperando o bloco de contenção terminar */
    int nabs, cabs;
    /* floats do contexto de formatação de bloco atual: [flo, nfl) em coordenadas do documento (caixa de margem) */
    struct flr { int x, y, w, h; u8 side; } *fl;
    int nfl, cfl, flo;
} lay_t;

static int rl(len_t l, int cw) {
    if (l.u == U_PX) return (int)(l.v + (l.v >= 0 ? 0.5f : -0.5f));
    if (l.u == U_PCT) { float r = l.cx ? css_calc_resolve(l.cx, (float)cw) : l.v * cw / 100.0f + l.px; return (int)(r + (r >= 0 ? 0.5f : -0.5f)); }
    return 0;
}
static int pxo(len_t l) { return l.u == U_PX ? (int)(l.v + 0.5f) : 0; }

static font_t *font_of(style_t *st) { return font_get(st->weight); }
static float fsize(style_t *st) { return (float)(int)(st->size * 2 + 0.5f) / 2.0f; }

static int mono_count(const char *t, int len) {
    int n = 0;
    for (int i = 0; i < len; i++) if (((u8)t[i] & 0xC0) != 0x80) n++;
    return n;
}

/* Ahem: todo glifo (e o espaço) avança 1em; ascendente 0,8em e descendente 0,2em */
static int ahem_em(style_t *st) { return (int)(fsize(st) + 0.5f); }
static int st_asc(style_t *st) { return st->ahem ? (int)(fsize(st) * 0.8f + 0.5f) : text_ascent(font_of(st), fsize(st)); }
static int st_desc(style_t *st) { return st->ahem ? ahem_em(st) - st_asc(st) : text_descent(font_of(st), fsize(st)); }

static void ahem_draw(surface_t *s, style_t *st, int x, int base, u32 col, const char *t, int len) {
    int em = ahem_em(st), A = st_asc(st), D = st_desc(st);
    for (int i = 0; i < len;) {
        u32 cp = (u8)t[i];
        int n = 1;
        if (cp >= 0xF0 && i + 3 < len) { cp = ((cp & 7) << 18) | (((u8)t[i + 1] & 63) << 12) | (((u8)t[i + 2] & 63) << 6) | ((u8)t[i + 3] & 63); n = 4; }
        else if (cp >= 0xE0 && i + 2 < len) { cp = ((cp & 15) << 12) | (((u8)t[i + 1] & 63) << 6) | ((u8)t[i + 2] & 63); n = 3; }
        else if (cp >= 0xC0 && i + 1 < len) { cp = ((cp & 31) << 6) | ((u8)t[i + 1] & 63); n = 2; }
        i += n;
        if (cp == ' ' || cp == 0xA0 || cp == '\t' || cp == 0x200B) { x += cp == 0x200B ? 0 : em; continue; }
        if (cp == 'p') gfx_fill(s, x, base, em, D, col);            /* só a parte de baixo */
        else if (cp == 0xC9) gfx_fill(s, x, base - A, em, A, col); /* É: só a parte de cima */
        else gfx_fill(s, x, base - A, em, A + D, col);
        x += em;
    }
}

static int text_w(style_t *st, const char *t, int len) {
    if (st->ahem) return mono_count(t, len) * ahem_em(st);
    if (st->mono) return mono_count(t, len) * mono_cell_w(fsize(st));
    return text_width_n(font_of(st), fsize(st), t, len);
}

static int line_height_of(style_t *st, int asc, int desc) {
    if (st->lh_mode == 1) return (int)(st->lh * st->size + 0.5f);
    if (st->lh_mode == 2) return (int)(st->lh + 0.5f);
    return (int)((asc + desc) * 1.1f + 0.5f);
}

/* ============================================================ pilhas temporárias */
static item_t *push_item(lay_t *L) {
    if (L->ni == L->ci) {
        int nc = L->ci ? L->ci * 2 : 1024;
        item_t *n = kmalloc(sizeof(item_t) * (usize)nc);
        if (!n) return NULL;
        if (L->it) { memcpy(n, L->it, sizeof(item_t) * (usize)L->ni); kfree(L->it); }
        L->it = n;
        L->ci = nc;
    }
    item_t *it = &L->it[L->ni++];
    memset(it, 0, sizeof *it);
    return it;
}
static frag_t *push_frag(lay_t *L) {
    if (L->nf == L->cf) {
        int nc = L->cf ? L->cf * 2 : 1024;
        frag_t *n = kmalloc(sizeof(frag_t) * (usize)nc);
        if (!n) return NULL;
        if (L->fr) { memcpy(n, L->fr, sizeof(frag_t) * (usize)L->nf); kfree(L->fr); }
        L->fr = n;
        L->cf = nc;
    }
    frag_t *f = &L->fr[L->nf++];
    memset(f, 0, sizeof *f);
    return f;
}
static line_t *push_line(lay_t *L) {
    if (L->nl == L->cl) {
        int nc = L->cl ? L->cl * 2 : 256;
        line_t *n = kmalloc(sizeof(line_t) * (usize)nc);
        if (!n) return NULL;
        if (L->ln) { memcpy(n, L->ln, sizeof(line_t) * (usize)L->nl); kfree(L->ln); }
        L->ln = n;
        L->cl = nc;
    }
    return &L->ln[L->nl++];
}

/* ============================================================ caixas */
static img_t *doc_css_image(doc_t *d, const char *url);
static box_t *nbox(lay_t *L, int kind, node_t *n, style_t *st) {
    box_t *b = arena_alloc(L->a, sizeof(box_t));
    if (!b) return NULL;
    b->kind = (u8)kind;
    b->node = n;
    b->st = st;
    b->colspan = b->rowspan = 1;
    if (n && st && kind != B_LINES) {
        if (st->bgi.url) b->bgim = doc_css_image(L->d, st->bgi.url);
        if (st->mask.url) b->maskim = doc_css_image(L->d, st->mask.url);
    }
    return b;
}
static void addc(box_t *p, box_t *c) {
    if (!p || !c) return;
    c->parent = p;
    if (p->last) p->last->next = c; else p->first = c;
    p->last = c;
}

static bool is_block_level(int d) {
    return d == D_BLOCK || d == D_LIST_ITEM || d == D_TABLE || d == D_CAPTION || d == D_ROW_GROUP || d == D_ROW || d == D_CELL;
}
static bool is_ctrl_tag(int t) { return t == T_INPUT || t == T_BUTTON || t == T_SELECT || t == T_TEXTAREA; }

/* ------------------------------------------------------------ imagens e controles */
img_t *doc_image(doc_t *d, const char *src) {
    char url[512];
    if (*src) url_resolve(d->base, src, url, sizeof url);
    else strcpy(url, "about:invalid#src-vazio");
    for (img_t *im = d->images; im; im = im->next) if (!strcmp(im->url, url)) return im;
    if (d->nimages >= 400) return NULL;
    img_t *im = kcalloc(1, sizeof(img_t));
    if (!im) return NULL;
    strncpy(im->url, url, sizeof im->url - 1);
    /* src="" é uma imagem quebrada (evento error), sem pedido */
    im->state = *src ? IMG_PENDING : IMG_ERROR;
    im->next = d->images;
    d->images = im;
    d->nimages++;
    return im;
}

/* imagem de background-image/mask-image: data: decodificada na hora (a URL pode passar do limite de img_t.url),
 * o resto pelo cache e pelo pump das imagens do documento */
static img_t *doc_css_image(doc_t *d, const char *url) {
    if (!url || !*url) return NULL;
    if (strncmp(url, "data:", 5)) return doc_image(d, url);
    u32 h = 2166136261u;
    usize n = 0;
    for (const char *p = url; *p; p++, n++) h = (h ^ (u8)*p) * 16777619u;
    char key[64];
    snprintf(key, sizeof key, "data:#css-%08x-%u", h, (unsigned)n);
    for (img_t *im = d->images; im; im = im->next) if (!strcmp(im->url, key)) return im;
    if (d->nimages >= 600) return NULL;
    img_t *im = kcalloc(1, sizeof(img_t));
    if (!im) return NULL;
    strcpy(im->url, key);
    char mime[64];
    usize len;
    u8 *data = frame_data_url(url, &len, mime, sizeof mime);
    if (data) { img_set_data(im, data, len); kfree(data); }
    im->state = im->surf || im->svg ? IMG_OK : IMG_ERROR;
    im->next = d->images;
    d->images = im;
    d->nimages++;
    return im;
}

static void img_attach(img_t *im, node_t *n) {
    for (int i = 0; i < im->nown; i++) if (im->own[i].n == n) { im->own[i].fired = false; return; }
    if (im->nown == im->cown) {
        int nc = im->cown ? im->cown * 2 : 2;
        void *no = krealloc(im->own, sizeof(*im->own) * nc);
        if (!no) return;
        im->own = no;
        im->cown = nc;
    }
    im->own[im->nown].n = n;
    im->own[im->nown].fired = false;
    im->nown++;
}

void img_update_node(doc_t *d, node_t *n, int viewport_w, float dpr) {
    char sb[512];
    const char *src = img_pick_src(n, viewport_w > 0 ? viewport_w : 1024, dpr > 0 ? dpr : 1.0f, sb, sizeof sb);
    if (!src) {
        /* sem src nem srcset: nenhuma imagem; src="" vira imagem quebrada */
        const char *raw = node_attr(n, "src");
        if (!raw || *raw) { n->img = NULL; return; }
        src = "";
    }
    img_t *im = doc_image(d, src);
    n->img = im;
    if (im) img_attach(im, n);
}

static void collapse_ws(const char *s, int n, char *out, int cap) {
    int k = 0;
    bool sp = false;
    for (int i = 0; i < n && k < cap - 2; i++) {
        if (isspace((u8)s[i])) { sp = k > 0; continue; }
        if (sp) { out[k++] = ' '; sp = false; }
        out[k++] = s[i];
    }
    out[k] = 0;
}

static node_t *form_of(node_t *n) {
    for (node_t *p = n->parent; p && p->type == N_ELEM; p = p->parent) if (p->tag == T_FORM) return p;
    return NULL;
}

static void collect_opts(lay_t *L, node_t *n, ctrl_t *c, const char **labs, const char **vals, int max) {
    for (node_t *o = n->first; o && c->nopts < max; o = o->next) {
        if (o->type != N_ELEM) continue;
        if (o->tag == T_OPTION) {
            sbuf_t t = {0};
            node_text_content(o, &t);
            char lab[96];
            collapse_ws(t.p ? t.p : "", t.len, lab, sizeof lab);
            sb_free(&t);
            labs[c->nopts] = arena_strndup(&L->d->arena, lab, -1);
            const char *v = node_attr(o, "value");
            vals[c->nopts] = v ? v : labs[c->nopts];
            if (node_attr(o, "selected")) c->sel = c->nopts;
            c->nopts++;
        } else collect_opts(L, o, c, labs, vals, max);
    }
}

/* texto que aparece na tela: pula subárvores com display:none (inclui o padrão "visually hidden" do css.c) */
static void visible_text(node_t *n, sbuf_t *out, int depth) {
    if (depth > 64) return;
    for (node_t *k = n->first; k; k = k->next) {
        if (k->type == N_TEXT) { sb_putn(out, k->text, k->len); continue; }
        if (k->type != N_ELEM || (k->st && k->st->display == D_NONE) || k->tag == T_SCRIPT || k->tag == T_STYLE) continue;
        /* fora do fluxo (absolute/fixed): não faz parte do rótulo; é assim que o "visually hidden" esconde texto */
        if (k->st && (k->st->position == 2 || k->st->position == 3)) continue;
        visible_text(k, out, depth + 1);
    }
}

static ctrl_t *make_ctrl(lay_t *L, node_t *n) {
    if (n->ctrl) return n->ctrl;
    doc_t *d = L->d;
    ctrl_t *c = arena_alloc(&d->arena, sizeof(ctrl_t));
    if (!c) return NULL;
    c->node = n;
    c->form = form_of(n);
    const char *type = node_attr(n, "type");
    const char *val = node_attr(n, "value");
    c->kind = C_TEXT;
    if (n->tag == T_INPUT) {
        if (!type || !*type) c->kind = C_TEXT;
        else if (!strcasecmp(type, "password")) c->kind = C_PASSWORD;
        else if (!strcasecmp(type, "submit")) c->kind = C_SUBMIT;
        else if (!strcasecmp(type, "reset")) c->kind = C_RESET;
        else if (!strcasecmp(type, "button") || !strcasecmp(type, "file")) c->kind = C_BUTTON;
        else if (!strcasecmp(type, "checkbox")) c->kind = C_CHECK;
        else if (!strcasecmp(type, "radio")) c->kind = C_RADIO;
        else if (!strcasecmp(type, "image")) c->kind = C_IMAGE;
        else if (!strcasecmp(type, "hidden")) c->kind = C_HIDDEN;
        else c->kind = C_TEXT;
        if (c->kind == C_SUBMIT) strncpy(c->label, val ? val : "Enviar", sizeof c->label - 1);
        else if (c->kind == C_RESET) strncpy(c->label, val ? val : "Redefinir", sizeof c->label - 1);
        else if (c->kind == C_BUTTON) strncpy(c->label, val ? val : (type && !strcasecmp(type, "file") ? "Escolher arquivo" : ""), sizeof c->label - 1);
        else if (c->kind == C_IMAGE) { const char *alt = node_attr(n, "alt"); strncpy(c->label, alt ? alt : "Enviar", sizeof c->label - 1); }
        c->checked = node_attr(n, "checked") != NULL;
        const char *sz = node_attr(n, "size");
        c->cols = sz ? atoi(sz) : 0;
    } else if (n->tag == T_BUTTON) {
        c->kind = (type && !strcasecmp(type, "button")) ? C_BUTTON : (type && !strcasecmp(type, "reset")) ? C_RESET : C_SUBMIT;
        sbuf_t t = {0};
        visible_text(n, &t, 0);
        collapse_ws(t.p ? t.p : "", t.len, c->label, sizeof c->label);
        sb_free(&t);
        /* botão só com ícone (elementos, sem texto visível) fica sem rótulo; vazio de verdade é "Enviar" */
        bool elems = false;
        for (node_t *k = n->first; k && !elems; k = k->next) elems = k->type == N_ELEM;
        if (!c->label[0] && !elems && c->kind == C_SUBMIT) strcpy(c->label, "Enviar");
    } else if (n->tag == T_SELECT) {
        c->kind = C_SELECT;
        const char **labs = arena_alloc(&d->arena, sizeof(char *) * 48);
        const char **vals = arena_alloc(&d->arena, sizeof(char *) * 48);
        c->opts = labs;
        c->vals = vals;
        collect_opts(L, n, c, labs, vals, 48);
    } else if (n->tag == T_TEXTAREA) {
        c->kind = C_TEXTAREA;
        const char *r = node_attr(n, "rows"), *co = node_attr(n, "cols");
        c->rows = r ? CLAMP(atoi(r), 1, 40) : 3;
        c->cols = co ? CLAMP(atoi(co), 4, 200) : 30;
    }
    c->cap = c->kind == C_TEXTAREA ? 4096 : 512;
    c->buf = kcalloc(1, (usize)c->cap);
    if (c->kind == C_TEXTAREA) {
        sbuf_t t = {0};
        node_text_content(n, &t);
        if (t.p) strncpy(c->buf, t.p, (usize)c->cap - 1);
        sb_free(&t);
    } else if (val && (c->kind == C_TEXT || c->kind == C_PASSWORD || c->kind == C_HIDDEN || c->kind == C_CHECK || c->kind == C_RADIO)) {
        strncpy(c->buf, val, (usize)c->cap - 1);
    }
    if (d->nctrls == d->cctrls) {
        int nc = d->cctrls ? d->cctrls * 2 : 16;
        ctrl_t **na = kmalloc(sizeof(ctrl_t *) * (usize)nc);
        if (!na) return c;
        if (d->ctrls) { memcpy(na, d->ctrls, sizeof(ctrl_t *) * (usize)d->nctrls); kfree(d->ctrls); }
        d->ctrls = na;
        d->cctrls = nc;
    }
    c->id = (d->ctrl_base ? d->ctrl_base : 100000) + d->nctrls;
    d->ctrls[d->nctrls++] = c;
    n->ctrl = c;
    return c;
}

/* tamanho intrínseco de um elemento substituído (conteúdo, sem bordas) */
static void replaced_size(lay_t *L, box_t *b, int cw, int *w, int *h) {
    node_t *n = b->node;
    style_t *st = b->st;
    float z = L->d->zoom;
    if (n->ctrl) {
        ctrl_t *c = n->ctrl;
        int fw = 0, fh = (int)(22 * z);
        font_t *f = font_get(FONT_REGULAR);
        switch (c->kind) {
        case C_TEXT: case C_PASSWORD: fw = c->cols > 0 ? MIN(c->cols * 8 + 14, 600) : 180; fw = (int)(fw * z); break;
        case C_SUBMIT: case C_RESET: case C_BUTTON: case C_IMAGE: fw = text_width(f, FONT_UI, c->label) + 26; fh = 22; break;
        case C_CHECK: case C_RADIO: fw = 16; fh = 16; break;
        case C_SELECT: {
            int mw = 40;
            for (int i = 0; i < c->nopts; i++) mw = MAX(mw, text_width(f, FONT_UI, c->opts[i]));
            fw = MIN(mw + 40, 400);
            fh = 22;
            break;
        }
        case C_TEXTAREA: fw = (int)(c->cols * 7.5f * z) + 12; fh = (int)(c->rows * 17 * z) + 10; break;
        default: break;
        }
        if (st->width.u == U_PX || st->width.u == U_PCT) fw = rl(st->width, cw) - (int)(st->border_box ? 0 : 0);
        if (st->height.u == U_PX && c->kind != C_CHECK && c->kind != C_RADIO) fh = rl(st->height, 0);
        *w = MAX(fw, 8);
        *h = fh;
        return;
    }
    int iw = 0, ih = 0;
    img_t *im = n->img;
    if (im && im->state == IMG_OK && im->surf) { iw = (int)(im->surf->w * z); ih = (int)(im->surf->h * z); }
    if (n->tag == T_CANVAS) {
        /* tamanho intrínseco = bitmap (atributos width/height, 300×150 por padrão); proporção mantida */
        int cw0, ch0;
        canvas_intrinsic(n, &cw0, &ch0);
        iw = (int)(cw0 * z + 0.5f); ih = (int)(ch0 * z + 0.5f);
        bool hw2 = st->width.u == U_PX || (st->width.u == U_PCT && cw > 0), hh2 = st->height.u == U_PX;
        int W = hw2 ? rl(st->width, cw) : iw, H = hh2 ? rl(st->height, 0) : ih;
        if (hw2 && !hh2) H = iw ? (int)((float)W * ih / iw + 0.5f) : ih;
        else if (hh2 && !hw2) W = ih ? (int)((float)H * iw / ih + 0.5f) : iw;
        if (st->max_w.u == U_PX || (st->max_w.u == U_PCT && cw > 0)) {
            int mx = rl(st->max_w, cw);
            if (W > mx && mx > 0) { if (!hh2) H = W ? (int)((float)H * mx / W + 0.5f) : H; W = mx; }
        }
        *w = MAX(W, 0);
        *h = MAX(H, 0);
        return;
    }
    if (n->tag == T_IFRAME) {
        /* tamanho padrão do HTML: 300x150 */
        int W = st->width.u == U_PX || (st->width.u == U_PCT && cw > 0) ? rl(st->width, cw) : (int)(300 * z);
        int H = st->height.u == U_PX ? rl(st->height, 0) : (int)(150 * z);
        *w = MAX(W, 0);
        *h = MAX(H, 0);
        return;
    }
    bool hw = st->width.u == U_PX || (st->width.u == U_PCT && cw > 0), hh = st->height.u == U_PX;
    int W = hw ? rl(st->width, cw) : 0, H = hh ? rl(st->height, 0) : 0;
    if (hw && hh) { *w = W; *h = H; }
    else if (hw) { *w = W; *h = iw ? (int)((float)W * ih / iw + 0.5f) : (im && im->state == IMG_OK ? W : 0); }
    else if (hh) { *h = H; *w = ih ? (int)((float)H * iw / ih + 0.5f) : 0; }
    else if (iw) { *w = iw; *h = ih; }
    else if (im && (im->state == IMG_ERROR || !im)) {
        const char *alt = node_attr(n, "alt");
        if (alt && *alt) { *w = MIN(text_width(font_get(FONT_REGULAR), 12 * z, alt) + 10, 300); *h = (int)(18 * z); }
        else { *w = 0; *h = 0; }
    } else { *w = 0; *h = 0; }
    if (!im) {
        const char *alt = node_attr(n, "alt");
        if (alt && *alt && !*w) { *w = MIN(text_width(font_get(FONT_REGULAR), 12 * z, alt) + 10, 300); *h = (int)(18 * z); }
    }
    /* max-width */
    if (st->max_w.u == U_PX || (st->max_w.u == U_PCT && cw > 0)) {
        int mx = rl(st->max_w, cw);
        if (*w > mx && mx > 0) { if (!hh) *h = *w ? (int)((float)*h * mx / *w + 0.5f) : *h; *w = mx; }
    }
    /* max-height, min-width e min-height (mantendo a proporção quando a outra dimensão é automática) */
    if (st->max_h.u == U_PX) {
        int mx = rl(st->max_h, 0);
        if (*h > mx && mx >= 0) { if (!hw) *w = *h ? (int)((float)*w * mx / *h + 0.5f) : *w; *h = mx; }
    }
    if (st->min_w.u == U_PX) {
        int mn = rl(st->min_w, 0);
        if (*w < mn) { if (!hh) *h = *w ? (int)((float)*h * mn / *w + 0.5f) : *h; *w = mn; }
    }
    if (st->min_h.u == U_PX) {
        int mn = rl(st->min_h, 0);
        if (*h < mn) { if (!hw) *w = *h ? (int)((float)*w * mn / *h + 0.5f) : *w; *h = mn; }
    }
}

/* ------------------------------------------------------------ itens inline */
static void push_text_item(lay_t *L, int kind, const char *t, int len, style_t *st, node_t *node, bool glue) {
    item_t *it = push_item(L);
    if (!it) return;
    it->kind = (u8)kind;
    it->t = t;
    it->len = len;
    it->st = st;
    it->node = node;
    it->glue = glue;
    it->bg = L->cur_bg;
    if (kind == IT_WORD) it->w = (short)MIN(text_w(st, t, len), 32000);
    else if (kind == IT_SPACE) it->w = (short)(st->ahem ? ahem_em(st) : st->mono ? mono_cell_w(fsize(st)) : text_width(font_of(st), fsize(st), " "));
}

static int last_kind(lay_t *L, int start) { return L->ni > start ? L->it[L->ni - 1].kind : -1; }

static const char *transform_text(lay_t *L, style_t *st, const char *t, int len, bool word_start) {
    if (st->transform == TT_NONE) return t;
    char *c = arena_strndup(L->a, t, len);
    for (int i = 0; i < len; i++) {
        bool up = st->transform == TT_UPPER || (st->transform == TT_CAPITALIZE && i == 0 && word_start);
        u8 ch = (u8)c[i];
        if (st->transform == TT_LOWER) c[i] = (char)tolower(ch);
        else if (up) {
            if (ch >= 'a' && ch <= 'z') c[i] = (char)(ch - 32);
            else if (ch == 0xC3 && i + 1 < len && (u8)c[i + 1] >= 0xA0 && (u8)c[i + 1] <= 0xBE && (u8)c[i + 1] != 0xB7) { c[i + 1] = (char)((u8)c[i + 1] - 0x20); i++; }
        }
    }
    return c;
}

static int lines_start_idx;

static void collect_text(lay_t *L, node_t *tn, style_t *st, node_t *owner) {
    const char *s = tn->text;
    int n = tn->len;
    int ws = st->ws;
    if (ws == WS_PRE || ws == WS_PRE_WRAP) {
        int i = 0;
        while (i <= n) {
            int j = i;
            while (j < n && s[j] != '\n') j++;
            if (j > i) {
                const char *t = s + i;
                int len = j - i;
                /* expande tabulações */
                bool tab = false;
                for (int k = 0; k < len; k++) if (t[k] == '\t' || t[k] == '\r') tab = true;
                if (tab) {
                    sbuf_t b = {0};
                    int col = 0;
                    for (int k = 0; k < len; k++) {
                        if (t[k] == '\r') continue;
                        if (t[k] == '\t') { do { sb_putc(&b, ' '); col++; } while (col % 8); }
                        else { sb_putc(&b, t[k]); if (((u8)t[k] & 0xC0) != 0x80) col++; }
                    }
                    t = arena_strndup(L->a, b.p ? b.p : "", b.len);
                    len = b.len;
                    sb_free(&b);
                }
                if (len) push_text_item(L, IT_WORD, t, len, st, owner, last_kind(L, lines_start_idx) == IT_WORD);
            }
            if (j < n) { item_t *it = push_item(L); if (it) { it->kind = IT_BREAK; it->st = st; } }
            i = j + 1;
        }
        return;
    }
    bool nowrap = ws == WS_NOWRAP;
    int i = 0;
    while (i < n) {
        if (isspace((u8)s[i])) {
            bool nl = false;
            while (i < n && isspace((u8)s[i])) { if (s[i] == '\n') nl = true; i++; }
            if (ws == WS_PRE_LINE && nl) { item_t *it = push_item(L); if (it) { it->kind = IT_BREAK; it->st = st; } continue; }
            int lk = last_kind(L, lines_start_idx);
            if (lk != IT_SPACE && lk != -1 && lk != IT_BREAK) push_text_item(L, IT_SPACE, " ", 1, st, owner, nowrap);
            continue;
        }
        int j = i;
        while (j < n && !isspace((u8)s[j])) j++;
        int lk = last_kind(L, lines_start_idx);
        bool glue = lk == IT_WORD || lk == IT_SPACER || (nowrap && lk == IT_SPACE);
        const char *t = transform_text(L, st, s + i, j - i, lk != IT_WORD);
        push_text_item(L, IT_WORD, t, j - i, st, owner, glue);
        i = j;
    }
}

typedef struct { box_t *lines; int start; box_t *cont; } lst_t;

static box_t *gen_block(lay_t *L, node_t *n);
static box_t *gen_atom(lay_t *L, node_t *n);
static void gen_children(lay_t *L, box_t *cont, node_t *n, lst_t *ls);

/* absolute/fixed: caixa própria, filha do bloco que a contém no DOM, fora das linhas e do fluxo */
static bool gen_abs(lay_t *L, box_t *cont, node_t *c) {
    if (!c->st || c->st->position < 2 || c->st->position > 3 || !cont) return false;
    bool repl = c->tag == T_IMG || c->tag == T_SVG || c->tag == T_IFRAME || c->tag == T_CANVAS || is_ctrl_tag(c->tag);
    box_t *b = repl ? gen_atom(L, c) : gen_block(L, c);
    if (!b) return true;
    b->inline_block = 0;
    b->abspos = c->st->position == 3 ? 2 : 1;
    addc(cont, b);
    return true;
}

/* float: caixa de bloco própria, filha do bloco que contém o texto, posta antes das linhas abertas */
static bool gen_float(lay_t *L, box_t *cont, node_t *c) {
    if (!c->st || !c->st->flt || !cont) return false;
    bool repl = c->tag == T_IMG || c->tag == T_SVG || c->tag == T_IFRAME || c->tag == T_CANVAS || is_ctrl_tag(c->tag);
    box_t *b = repl ? gen_atom(L, c) : gen_block(L, c);
    if (!b) return true;
    b->inline_block = 0;
    b->flt = c->st->flt;
    addc(cont, b);
    return true;
}

static void lines_begin(lay_t *L, lst_t *ls) {
    if (ls->lines) return;
    ls->lines = nbox(L, B_LINES, NULL, ls->cont->st);
    ls->lines->is_anon = 1;
    ls->start = L->ni;
    lines_start_idx = L->ni;
}

static void lines_end(lay_t *L, lst_t *ls) {
    if (!ls->lines) return;
    int n = L->ni - ls->start;
    bool content = false;
    for (int i = ls->start; i < L->ni; i++) if (L->it[i].kind != IT_SPACE) { content = true; break; }
    if (content && n > 0) {
        item_t *its = arena_alloc(L->a, sizeof(item_t) * (usize)n);
        if (its) {
            memcpy(its, L->it + ls->start, sizeof(item_t) * (usize)n);
            ls->lines->items = its;
            ls->lines->nitems = n;
            addc(ls->cont, ls->lines);
        }
    }
    L->ni = ls->start;
    ls->lines = NULL;
}

static void push_anchor(lay_t *L, node_t *n) {
    if (!node_attr(n, "id") && !(n->tag == T_A && node_attr(n, "name"))) return;
    item_t *it = push_item(L);
    if (it) { it->kind = IT_ANCHOR; it->node = n; it->st = n->st; }
}

static void inline_node(lay_t *L, node_t *c, lst_t *ls);

/* filhos para a geração de caixas: ::before, os filhos do DOM, ::after; um elemento com display: contents some e os
 * filhos dele (com os ::before/::after dele) entram no lugar, recursivamente (CSS Display 3, 2.5) */
/* árvore achatada do Shadow DOM: o hospedeiro mostra a árvore de sombra; um <slot> com nós atribuídos mostra
 * esses nós (filhos do hospedeiro) no lugar do conteúdo reserva */
static node_t *flat_kids(node_t *n) {
    if (n->shadow && !n->shadow_mode) return n->shadow->first;
    return n->sfirst ? n->sfirst : n->first;
}
static node_t *flat_next(node_t *c) {
    if (c->aslot) { for (node_t *x = c->next; x; x = x->next) if (x->aslot == c->aslot) return x; return NULL; }
    return c->next;
}
static node_t *flat_parent(node_t *c) {
    if (c->aslot) return c->aslot;
    node_t *p = c->parent;
    return p && p->shadow_mode ? p->shadow : p;
}
static node_t *raw_first(node_t *n) { node_t *k = flat_kids(n); return n->pse[0] ? n->pse[0] : k ? k : n->pse[1]; }
static node_t *raw_next(node_t *p, node_t *c) {
    if (c == p->pse[1]) return NULL;
    if (c == p->pse[0]) { node_t *k = flat_kids(p); return k ? k : p->pse[1]; }
    node_t *nx = flat_next(c);
    return nx ? nx : p->pse[1];
}
static bool is_contents(node_t *c) { return c->type == N_ELEM && c->st && c->st->contents && c->st->display != D_NONE; }
/* o próximo depois de c (sem descer em c), subindo dos elementos contents até n */
static node_t *vadv(node_t *n, node_t *c) {
    for (int guard = 0; c && guard < 64; guard++) {
        node_t *p = flat_parent(c);
        if (!p) return NULL;
        node_t *nx = raw_next(p, c);
        if (nx) return nx;
        if (p == n) return NULL;
        c = p;
    }
    return NULL;
}
/* a partir do candidato c, o primeiro nó que gera caixa (desce nos contents, pula os vazios) */
static node_t *vsettle(node_t *n, node_t *c) {
    for (int guard = 0; c && guard < 100000; guard++) {
        if (!is_contents(c)) return c;
        node_t *f = raw_first(c);
        c = f ? f : vadv(n, c);
    }
    return NULL;
}
static node_t *vfirst(node_t *n) { return vsettle(n, raw_first(n)); }
static node_t *vnext(node_t *n, node_t *c) { return vsettle(n, vadv(n, c)); }

static void inline_children(lay_t *L, node_t *n, lst_t *ls) {
    for (node_t *c = vfirst(n); c; c = vnext(n, c)) {
        node_t *fp = flat_parent(c);
        if (c->type == N_TEXT) collect_text(L, c, fp && fp != n && fp->st ? fp->st : n->st, fp && fp != n ? fp : n);
        else if (c->type == N_ELEM && c->st && c->st->display != D_NONE) inline_node(L, c, ls);
    }
}

static void push_spacer(lay_t *L, style_t *st, node_t *n, int w) {
    item_t *it = push_item(L);
    if (!it) return;
    int lk = L->ni >= 2 ? L->it[L->ni - 2].kind : -1;
    if (L->ni - 1 <= lines_start_idx) lk = -1;
    it->kind = IT_SPACER;
    it->w = (short)w;
    it->st = st;
    it->node = n;
    it->bg = L->cur_bg;
    it->glue = lk == IT_WORD || lk == IT_SPACER;
}

static void inline_node(lay_t *L, node_t *c, lst_t *ls) {
    style_t *st = c->st;
    int d = st->display;
    if (gen_abs(L, ls->cont, c) || gen_float(L, ls->cont, c)) return;
    if (c->tag == T_BR) { item_t *it = push_item(L); if (it) { it->kind = IT_BREAK; it->st = st; it->node = c; } return; }
    if (c->tag == T_WBR) { item_t *it = push_item(L); if (it) { it->kind = IT_SPACE; it->w = 0; it->st = st; } return; }
    if (c->tag == T_IMG || c->tag == T_SVG || c->tag == T_IFRAME || c->tag == T_CANVAS || is_ctrl_tag(c->tag) || d == D_INLINE_BLOCK || d == D_INLINE_TABLE) {
        box_t *a = gen_atom(L, c);
        if (!a) return;
        push_anchor(L, c);
        item_t *it = push_item(L);
        if (!it) return;
        it->kind = IT_ATOM;
        it->atom = a;
        it->st = st;
        it->node = c;
        it->bg = L->cur_bg;
        /* sem oportunidade de quebra antes dele quando o pai não quebra linha (white-space: nowrap/pre) */
        {
            style_t *ps = c->parent && c->parent->st ? c->parent->st : st;
            int k = L->ni - 2;
            while (k >= lines_start_idx && L->it[k].kind == IT_ANCHOR) k--;
            int pl = k >= lines_start_idx ? L->it[k].kind : -1;
            it->glue = (ps->ws == WS_NOWRAP || ps->ws == WS_PRE) && pl != -1 && pl != IT_BREAK;
        }
        return;
    }
    if (is_block_level(d)) {
        /* bloco dentro de inline sem has_block (não deveria ocorrer): trata como atom */
        box_t *a = gen_block(L, c);
        if (!a) return;
        a->inline_block = 1;
        item_t *it = push_item(L);
        if (it) { it->kind = IT_ATOM; it->atom = a; it->st = st; it->node = c; }
        return;
    }
    push_anchor(L, c);
    u32 old = L->cur_bg;
    if (C_A(st->bg)) L->cur_bg = st->bg;
    int lw = pxo(st->margin[3]) + (int)st->bw[3] + pxo(st->pad[3]);
    int rw = pxo(st->margin[1]) + (int)st->bw[1] + pxo(st->pad[1]);
    if (lw > 0) push_spacer(L, st, c, lw);
    inline_children(L, c, ls);
    if (rw > 0) push_spacer(L, st, c, rw);
    L->cur_bg = old;
}

static void gen_children(lay_t *L, box_t *cont, node_t *n, lst_t *ls) {
    if (++L->depth > 300) { L->depth--; return; }
    for (node_t *c = vfirst(n); c; c = vnext(n, c)) {
        if (c->type == N_TEXT) {
            if (c->st && c->st->display == D_NONE) continue;   /* texto solto de <details> fechado */
            /* espaço puro antes de qualquer conteúdo não abre linhas */
            if (!ls->lines) {
                bool ws = true;
                if (n->st->ws == WS_NORMAL || n->st->ws == WS_NOWRAP) { for (int i = 0; i < c->len; i++) if (!isspace((u8)c->text[i])) { ws = false; break; } }
                else ws = false;
                if (ws) continue;
            }
            lines_begin(L, ls);
            node_t *fp = flat_parent(c);
            collect_text(L, c, fp && fp != n && fp->st ? fp->st : n->st, fp && fp != n ? fp : n);
            continue;
        }
        if (c->type != N_ELEM || !c->st || c->st->display == D_NONE) continue;
        if (gen_abs(L, cont, c) || gen_float(L, cont, c)) continue;
        int d = c->st->display;
        if (c->tag != T_IMG && c->tag != T_SVG && c->tag != T_IFRAME && c->tag != T_CANVAS && !is_ctrl_tag(c->tag) && is_block_level(d)) {
            lines_end(L, ls);
            u32 obg = L->cur_bg;
            L->cur_bg = 0;   /* o bloco pinta o próprio fundo: o do inline em volta não desce */
            box_t *b = gen_block(L, c);
            L->cur_bg = obg;
            if (b) addc(cont, b);
            continue;
        }
        if ((c->tag == T_IMG || c->tag == T_SVG || c->tag == T_IFRAME || c->tag == T_CANVAS || is_ctrl_tag(c->tag)) && is_block_level(d)) {
            lines_end(L, ls);
            box_t *b = gen_atom(L, c);
            if (b) addc(cont, b);
            continue;
        }
        if (d == D_INLINE && c->has_block) {
            /* inline com blocos dentro: transparente; as partes em linha mantêm o fundo dele (CSS 2.1, 9.2.1.1) */
            push_anchor(L, c);
            u32 oldbg = L->cur_bg;
            if (C_A(c->st->bg)) L->cur_bg = c->st->bg;
            gen_children(L, cont, c, ls);
            L->cur_bg = oldbg;
            continue;
        }
        lines_begin(L, ls);
        inline_node(L, c, ls);
    }
    L->depth--;
}

static const char *roman(lay_t *L, int v, bool upper) {
    static const int vals[] = {1000, 900, 500, 400, 100, 90, 50, 40, 10, 9, 5, 4, 1};
    static const char *syms[] = {"m", "cm", "d", "cd", "c", "xc", "l", "xl", "x", "ix", "v", "iv", "i"};
    char buf[32];
    int k = 0;
    if (v <= 0 || v > 3999) { snprintf(buf, sizeof buf, "%d.", v); return arena_strndup(L->a, buf, -1); }
    for (int i = 0; i < 13; i++) while (v >= vals[i]) { for (const char *s = syms[i]; *s; s++) buf[k++] = upper ? (char)toupper(*s) : *s; v -= vals[i]; }
    buf[k++] = '.';
    buf[k] = 0;
    return arena_strndup(L->a, buf, -1);
}

static const char *list_marker(lay_t *L, node_t *n, style_t *st) {
    if (st->list == LS_NONE) return NULL;
    if (st->list == LS_DISC) return "\x01";
    if (st->list == LS_CIRCLE) return "\x02";
    if (st->list == LS_SQUARE) return "\x03";
    node_t *p = n->parent;
    int idx = 1;
    if (p) { const char *s = node_attr(p, "start"); if (s) idx = atoi(s); }
    for (node_t *q = p ? p->first : NULL; q && q != n; q = q->next) {
        if (q->type != N_ELEM || !q->st || q->st->display != D_LIST_ITEM) continue;
        const char *v = node_attr(q, "value");
        idx = v ? atoi(v) + 1 : idx + 1;
    }
    const char *v = node_attr(n, "value");
    if (v) idx = atoi(v);
    char buf[24];
    if (st->list == LS_LALPHA || st->list == LS_UALPHA) {
        int k = idx - 1;
        if (k < 0) k = 0;
        char a = (char)((st->list == LS_LALPHA ? 'a' : 'A') + k % 26);
        snprintf(buf, sizeof buf, "%c.", a);
    } else if (st->list == LS_LROMAN || st->list == LS_UROMAN) return roman(L, idx, st->list == LS_UROMAN);
    else snprintf(buf, sizeof buf, "%d.", idx);
    return arena_strndup(L->a, buf, -1);
}

static box_t *gen_table(lay_t *L, node_t *n);

static box_t *gen_block(lay_t *L, node_t *n) {
    style_t *st = n->st;
    if (st->display == D_TABLE || st->display == D_INLINE_TABLE) return gen_table(L, n);
    box_t *b = nbox(L, B_BLOCK, n, st);
    if (!b) return NULL;
    if (st->display == D_LIST_ITEM) b->marker = list_marker(L, n, st);
    lst_t ls = {NULL, 0, b};
    int save_start = lines_start_idx;
    gen_children(L, b, n, &ls);
    lines_end(L, &ls);
    lines_start_idx = save_start;
    return b;
}

/* formatos que o motor decodifica (type de <source>) */
static bool img_type_ok(const char *t) {
    if (!t || !*t) return true;
    static const char *ok[] = { "image/png", "image/jpeg", "image/jpg", "image/pjpeg", "image/gif", "image/bmp", "image/webp",
                                "image/x-portable-pixmap", "image/apng", "image/svg+xml" };
    for (unsigned i = 0; i < ARRAY_LEN(ok); i++) if (!strncasecmp(t, ok[i], strlen(ok[i])) && (!t[strlen(ok[i])] || t[strlen(ok[i])] == ';')) return true;
    return false;
}

/* escolhe um candidato de srcset: descritor x mais próximo acima do dpr, ou w mais próximo acima da largura
 * de exibição (sizes simplificado: a largura da janela), ou o maior se nenhum alcança */
static bool pick_srcset(const char *ss, int vw, float dpr, char *buf, int cap) {
    const char *best = NULL; int bestn = 0; float bestv = 0; bool best_over = false;
    float want_x = dpr, want_w = vw * dpr;
    const char *p = ss;
    while (*p) {
        while (*p == ',' || isspace(*p)) p++;
        if (!*p) break;
        const char *u = p;
        while (*p && !isspace(*p) && !(*p == ',' && (isspace(p[1]) || !p[1]))) p++;
        int un = (int)(p - u);
        while (un > 0 && u[un - 1] == ',') un--;
        float v = 1; bool isw = false;
        while (isspace(*p)) p++;
        if (*p && *p != ',') {
            const char *dsc = p;
            while (*p && *p != ',') p++;
            float num = 0, frac = 0.1f; bool dot = false;
            const char *q = dsc;
            for (; q < p && ((*q >= '0' && *q <= '9') || *q == '.'); q++) {
                if (*q == '.') dot = true;
                else if (!dot) num = num * 10 + (*q - '0');
                else { num += (*q - '0') * frac; frac /= 10; }
            }
            if (q < p && (*q == 'w' || *q == 'W')) { isw = true; v = num; }
            else if (q < p && (*q == 'x' || *q == 'X')) v = num;
            else if (q < p && *q == 'h') v = 1;
        }
        if (un > 0) {
            float target = isw ? want_w : want_x;
            bool over = v >= target;
            bool better = !best || (over && (!best_over || v < bestv)) || (!over && !best_over && v > bestv);
            if (better) { best = u; bestn = un; bestv = v; best_over = over; }
        }
    }
    if (!best || bestn >= cap) return false;
    memcpy(buf, best, bestn);
    buf[bestn] = 0;
    return true;
}

const char *img_pick_src(node_t *n, int vw, float dpr, char *buf, int cap) {
    if (n->parent && n->parent->tag == T_PICTURE)
        for (node_t *c = n->parent->first; c && c != n; c = c->next) {
            if (c->type != N_ELEM || c->tag != T_SOURCE) continue;
            const char *ss = node_attr(c, "srcset");
            if (!ss || !*ss || !img_type_ok(node_attr(c, "type")) || !css_media_ok(node_attr(c, "media"), vw)) continue;
            if (pick_srcset(ss, vw, dpr, buf, cap)) return buf;
        }
    const char *ss = node_attr(n, "srcset");
    if (ss && *ss && pick_srcset(ss, vw, dpr, buf, cap)) return buf;
    const char *src = node_attr(n, "src");
    if (!src || !*src) src = node_attr(n, "data-src");
    if (!src || !*src) { ss = node_attr(n, "data-srcset"); if (ss && *ss && pick_srcset(ss, vw, dpr, buf, cap)) return buf; }
    return src && *src ? src : NULL;
}

/* sprites: o conteúdo dos outros <svg> da página que definem <symbol>/<defs>, para <use href="#..."> */
static void svg_sprites(node_t *root, node_t *self, sbuf_t *out) {
    for (node_t *c = root->first; c; c = c->next) {
        if (c->type != N_ELEM) continue;
        if (c->tag == T_SVG && c != self && c->text && (strstr(c->text, "<symbol") || strstr(c->text, "<defs"))) {
            const char *in = strchr(c->text, '>'), *end = c->text + c->len;
            const char *close = end;
            for (const char *q = end - 1; q > c->text; q--) if (!strncasecmp(q, "</svg", 5)) { close = q; break; }
            if (in && in + 1 < close && in[-1] != '/' && out->len + (close - in) < (4 << 20)) sb_putn(out, in + 1, (int)(close - in - 1));
        } else if (c->first) svg_sprites(c, self, out);
    }
}

static box_t *gen_atom(lay_t *L, node_t *n) {
    if (n->tag == T_IFRAME || n->tag == T_CANVAS) return nbox(L, B_REPLACED, n, n->st);   /* conteúdo do <canvas> é só reserva */
    if (n->tag == T_SVG) {
        box_t *b = nbox(L, B_REPLACED, n, n->st);
        if (!b) return NULL;
        if (n->svgdirty) {
            /* mudado pelo JS: a fonte vem da subárvore do DOM */
            n->svgdirty = 0;
            sbuf_t x = { 0 };
            node_xml(n, &x);
            n->text = arena_strndup(&L->d->arena, x.p ? x.p : "", x.len);
            n->len = x.len;
            sb_free(&x);
            if (n->img) {
                img_t *old = n->img;
                surface_free(old->surf); surface_free(old->scaled);
                if (old->svg) kfree(old->svg);
                old->surf = old->scaled = NULL; old->svg = NULL; old->svglen = 0; old->svgcolor = 0;
            }
        }
        bool reuse = n->img && !n->img->surf && !n->img->svg;
        if ((!n->img || reuse) && n->text && (reuse || L->d->nimages < 400)) {
            img_t *im = reuse ? n->img : kcalloc(1, sizeof(img_t));
            if (im) {
                snprintf(im->url, sizeof im->url, "about:svg#%d", n->index);
                sbuf_t sp = { 0 };
                if (strstr(n->text, "<use")) svg_sprites(L->d->root, n, &sp);
                if (sp.len) {
                    /* fonte autossuficiente: as definições dos sprites entram num <defs> antes do </svg> final */
                    const char *close = n->text + n->len;
                    for (const char *q = n->text + n->len - 1; q > n->text; q--) if (!strncasecmp(q, "</svg", 5)) { close = q; break; }
                    sbuf_t all = { 0 };
                    sb_putn(&all, n->text, (int)(close - n->text));
                    sb_puts(&all, "<defs>");
                    sb_putn(&all, sp.p, sp.len);
                    sb_puts(&all, "</defs>");
                    sb_putn(&all, close, (int)(n->text + n->len - close));
                    img_set_data(im, (const u8 *)all.p, (usize)all.len);
                    sb_free(&all);
                } else img_set_data(im, (const u8 *)n->text, (usize)n->len);
                sb_free(&sp);
                if (im->surf && n->st && (n->st->color & 0xFFFFFF)) {
                    im->svgcolor = n->st->color;
                    surface_free(im->surf);
                    im->surf = svg_render_ex(im->svg, im->svglen, 0, 0, im->svgcolor);
                }
                im->state = im->surf ? IMG_OK : IMG_ERROR;
                if (!reuse) {
                    im->next = L->d->images;
                    L->d->images = im;
                    L->d->nimages++;
                    n->img = im;
                }
            }
        }
        return b;
    }
    if (n->tag == T_IMG) {
        box_t *b = nbox(L, B_REPLACED, n, n->st);
        if (!b) return NULL;
        if (!n->img) img_update_node(L->d, n, L->d->vw > 0 ? L->d->vw : L->d->layout_w, L->d->zoom > 0 ? L->d->zoom : 1.0f);
        return b;
    }
    if (is_ctrl_tag(n->tag)) {
        ctrl_t *c = make_ctrl(L, n);
        if (!c || c->kind == C_HIDDEN) return NULL;
        return nbox(L, B_REPLACED, n, n->st);
    }
    box_t *b = gen_block(L, n);
    if (b) b->inline_block = 1;
    return b;
}

/* ------------------------------------------------------------ tabelas */
static box_t *gen_cell(lay_t *L, node_t *n) {
    box_t *b = nbox(L, B_CELL, n, n->st);
    if (!b) return NULL;
    const char *cs = node_attr(n, "colspan"), *rs = node_attr(n, "rowspan");
    b->colspan = cs ? CLAMP(atoi(cs), 1, 64) : 1;
    b->rowspan = rs ? CLAMP(atoi(rs), 1, 64) : 1;
    lst_t ls = {NULL, 0, b};
    int save_start = lines_start_idx;
    gen_children(L, b, n, &ls);
    lines_end(L, &ls);
    lines_start_idx = save_start;
    return b;
}

static void row_cells(lay_t *L, box_t *r, node_t *n) {
    for (node_t *c = n->first; c; c = c->next) {
        if (c->type != N_ELEM || !c->st || c->st->display == D_NONE) continue;
        if (c->st->display == D_CELL) addc(r, gen_cell(L, c));
        else if (c->tag == T_FORM || c->st->display == D_INLINE) row_cells(L, r, c);
        else {
            /* bloco solto numa linha: vira célula anônima */
            box_t *cell = nbox(L, B_CELL, c, c->st);
            if (!cell) continue;
            box_t *b = gen_block(L, c);
            addc(cell, b);
            addc(r, cell);
        }
    }
}

static void table_rows(lay_t *L, box_t *t, node_t *n) {
    for (node_t *c = n->first; c; c = c->next) {
        if (c->type != N_ELEM || !c->st || c->st->display == D_NONE) continue;
        int d = c->st->display;
        if (d == D_ROW) {
            box_t *r = nbox(L, B_ROW, c, c->st);
            if (!r) continue;
            row_cells(L, r, c);
            addc(t, r);
        } else if (d == D_CAPTION) {
            box_t *cap = nbox(L, B_BLOCK, c, c->st);
            if (!cap) continue;
            cap->is_anon = 2;
            lst_t ls = {NULL, 0, cap};
            int save = lines_start_idx;
            gen_children(L, cap, c, &ls);
            lines_end(L, &ls);
            lines_start_idx = save;
            addc(t, cap);
        } else if (d == D_CELL) {
            box_t *r = t->last;
            if (!r || r->kind != B_ROW || r->is_anon != 3) {
                r = nbox(L, B_ROW, NULL, t->st);
                if (!r) continue;
                r->is_anon = 3;
                addc(t, r);
            }
            addc(r, gen_cell(L, c));
        } else if (d == D_COLUMN) {
            continue;
        } else table_rows(L, t, c);
    }
}

static box_t *gen_table(lay_t *L, node_t *n) {
    box_t *t = nbox(L, B_TABLE, n, n->st);
    if (!t) return NULL;
    table_rows(L, t, n);
    if (n->st->display == D_INLINE_TABLE) t->inline_block = 1;
    return t;
}

/* ============================================================ métricas */
static void metrics(box_t *b, int cw) {
    style_t *st = b->st;
    if (b->kind == B_LINES || b->kind == B_ROW) { memset(b->m, 0, sizeof b->m); memset(b->p, 0, sizeof b->p); memset(b->b, 0, sizeof b->b); return; }
    for (int i = 0; i < 4; i++) {
        b->m[i] = st->margin[i].u == U_AUTO ? 0 : (float)rl(st->margin[i], cw);
        b->p[i] = (float)rl(st->pad[i], cw);
        b->b[i] = st->bw[i];
    }
    if (b->kind == B_CELL) { b->m[0] = b->m[1] = b->m[2] = b->m[3] = 0; }
}

static int hz(box_t *b) { return (int)(b->p[1] + b->p[3] + b->b[1] + b->b[3]); }
static int vt(box_t *b) { return (int)(b->p[0] + b->p[2] + b->b[0] + b->b[2]); }

static void minmax(lay_t *L, box_t *b);

/* unidades inline para min/max */
static void lines_minmax(lay_t *L, box_t *b) {
    int mn = 0, mx = 0, cur = 0, pend = 0;
    bool has = false;
    for (int i = 0; i < b->nitems;) {
        item_t *it = &b->items[i];
        if (it->kind == IT_SPACE) { if (has) pend = it->w; i++; continue; }
        if (it->kind == IT_BREAK) { mx = MAX(mx, cur); cur = 0; pend = 0; has = false; i++; continue; }
        if (it->kind == IT_ANCHOR) { i++; continue; }
        int uw = 0, umax = 0;
        int j = i;
        do {
            item_t *x = &b->items[j];
            if (x->kind == IT_ATOM) {
                box_t *a = x->atom;
                minmax(L, a);
                int ml = pxo(a->st->margin[1]) + pxo(a->st->margin[3]);
                uw += a->minw + ml;
                umax += a->maxw + ml;
            } else { uw += x->w; umax += x->w; }
            j++;
        } while (j < b->nitems && (b->items[j].glue || b->items[j].kind == IT_ANCHOR) && b->items[j].kind != IT_BREAK && b->items[j].kind != IT_ANCHOR);
        mn = MAX(mn, uw);
        cur += pend + umax;
        pend = 0;
        has = true;
        i = j;
    }
    mx = MAX(mx, cur);
    b->minw = mn;
    b->maxw = mx;
}

typedef struct { box_t *cell; int row, col; } gcell_t;

static int build_grid(lay_t *L, box_t *t, gcell_t **out, int *nrows, int *ncols) {
    int cap = 64, n = 0;
    gcell_t *g = kmalloc(sizeof(gcell_t) * (usize)cap);
    if (!g) return 0;
    int occ[256];
    memset(occ, 0, sizeof occ);
    int row = 0, maxc = 0;
    for (box_t *r = t->first; r; r = r->next) {
        if (r->kind != B_ROW) continue;
        int col = 0;
        for (box_t *c = r->first; c; c = c->next) {
            while (col < 256 && occ[col] > 0) col++;
            if (col >= 256) break;
            if (n == cap) {
                cap *= 2;
                gcell_t *ng = kmalloc(sizeof(gcell_t) * (usize)cap);
                if (!ng) break;
                memcpy(ng, g, sizeof(gcell_t) * (usize)n);
                kfree(g);
                g = ng;
            }
            g[n++] = (gcell_t){c, row, col};
            int cs = MIN(c->colspan, 256 - col);
            for (int k = 0; k < cs; k++) occ[col + k] = MAX(occ[col + k], c->rowspan);
            col += cs;
            maxc = MAX(maxc, col);
        }
        for (int k = 0; k < 256; k++) if (occ[k] > 0) occ[k]--;
        row++;
    }
    *out = g;
    *nrows = row;
    *ncols = maxc;
    return n;
}

static float table_spacing(box_t *t) { return t->st->collapse ? 0 : t->st->spacing; }
static float table_spacing_v(box_t *t) { return t->st->collapse ? 0 : t->st->spacing_v; }

static void table_columns(lay_t *L, box_t *t, gcell_t *g, int n, int ncols, int *cmin, int *cmax, int *cfix, float *cpct) {
    for (int c = 0; c < ncols; c++) { cmin[c] = cmax[c] = 0; cfix[c] = -1; cpct[c] = 0; }
    int sp = (int)table_spacing(t);
    for (int pass = 0; pass < 2; pass++) {
        for (int i = 0; i < n; i++) {
            box_t *c = g[i].cell;
            int col = g[i].col, cs = MIN(c->colspan, ncols - col);
            if ((pass == 0) != (cs == 1)) continue;
            minmax(L, c);
            int fix = -1;
            if (c->st->width.u == U_PX) fix = rl(c->st->width, 0) + (c->st->border_box ? 0 : hz(c));
            if (cs == 1) {
                cmin[col] = MAX(cmin[col], c->minw);
                cmax[col] = MAX(cmax[col], c->maxw);
                if (fix >= 0) cfix[col] = MAX(cfix[col], fix);
                if (c->st->width.u == U_PCT) cpct[col] = MAX(cpct[col], c->st->width.v);
            } else {
                int smin = sp * (cs - 1), smax = sp * (cs - 1);
                for (int k = 0; k < cs; k++) { smin += cmin[col + k]; smax += cmax[col + k]; }
                if (c->minw > smin) { int ex = c->minw - smin; for (int k = 0; k < cs; k++) cmin[col + k] += ex / cs + (k < ex % cs); }
                if (c->maxw > smax) { int ex = c->maxw - smax; for (int k = 0; k < cs; k++) cmax[col + k] += ex / cs + (k < ex % cs); }
            }
        }
    }
    for (int c = 0; c < ncols; c++) {
        if (cfix[c] >= 0) { cmax[c] = MAX(cfix[c], cmin[c]); }
        if (cmax[c] < cmin[c]) cmax[c] = cmin[c];
    }
}

static void minmax(lay_t *L, box_t *b) {
    if (b->has_minmax) return;
    b->has_minmax = 1;
    style_t *st = b->st;
    int h = 0;
    if (b->kind != B_LINES && b->kind != B_ROW) {
        for (int i = 1; i <= 3; i += 2) h += pxo(st->pad[i]) + (int)st->bw[i];
    }
    if (b->kind == B_LINES) { lines_minmax(L, b); return; }
    if (b->kind == B_REPLACED) {
        int w, hh;
        replaced_size(L, b, 0, &w, &hh);
        if (st->width.u == U_PCT || st->max_w.u == U_PCT) { b->minw = 0; b->maxw = w + h; }
        else b->minw = b->maxw = w + h;
        if (st->width.u == U_PCT && b->node->img && b->node->img->surf) b->maxw = (int)(b->node->img->surf->w * L->d->zoom) + h;
        return;
    }
    if (b->kind == B_TABLE) {
        gcell_t *g;
        int nr, nc;
        int n = build_grid(L, b, &g, &nr, &nc);
        int cmin[256], cmax[256], cfix[256];
        float cpct[256];
        table_columns(L, b, g, n, nc, cmin, cmax, cfix, cpct);
        kfree(g);
        int sp = (int)table_spacing(b);
        int smin = sp * (nc + 1), smax = sp * (nc + 1);
        for (int c = 0; c < nc; c++) { smin += cmin[c]; smax += cmax[c]; }
        for (box_t *c = b->first; c; c = c->next) if (c->kind == B_BLOCK) { minmax(L, c); smin = MAX(smin, c->minw); smax = MAX(smax, c->maxw); }
        b->minw = smin + h;
        b->maxw = smax + h;
        if (st->width.u == U_PX) { int w = rl(st->width, 0) + (st->border_box ? 0 : h); b->minw = MAX(b->minw, w); b->maxw = b->minw; }
        return;
    }
    int mn = 0, mx = 0;
    bool frow = st->flex && !st->flex_col && b->kind == B_BLOCK;
    int nk = 0;
    int fsum = 0;
    for (box_t *c = b->first; c; c = c->next) {
        if (c->abspos) continue;
        minmax(L, c);
        int m = 0;
        if (c->kind != B_LINES) m = pxo(c->st->margin[1]) + pxo(c->st->margin[3]);
        if (frow) {
            /* flex em linha: os itens ficam lado a lado (sem wrap, nem o mínimo cabe em menos) */
            int g = nk++ ? (int)st->gap_col : 0;
            mn = st->flex_wrap ? MAX(mn, c->minw + m) : mn + c->minw + m + g;
            mx += c->maxw + m + g;
            continue;
        }
        mn = MAX(mn, c->minw + m);
        if (c->flt) {
            /* floats seguidos ficam lado a lado: o max-content soma a fileira (clear começa outra) */
            if (c->st->clear) fsum = 0;
            fsum += c->maxw + m;
            mx = MAX(mx, fsum);
            continue;
        }
        fsum = 0;
        mx = MAX(mx, c->maxw + m);
    }
    if (st->grid && b->kind == B_BLOCK && st->gcols.n && !st->gcols.rep_mode) {
        /* grid: colunas de tamanho fixo somam; as outras contam pelo item mais largo */
        int fixed = (int)(st->gap_col * (st->gcols.n - 1)), nflex = 0;
        for (int i = 0; i < st->gcols.n; i++) {
            if (st->gcols.t[i].mx.u == U_PX) fixed += (int)st->gcols.t[i].mx.v;
            else if (st->gcols.t[i].mn.u == U_PX) { fixed += (int)st->gcols.t[i].mn.v; nflex++; }
            else nflex++;
        }
        mn = nflex ? MAX(mn, fixed) : fixed;
        mx = nflex ? fixed + mx * nflex : fixed;
    }
    if (st->width.u == U_PX && b->kind != B_ROW) {
        int w = rl(st->width, 0) + (st->border_box ? 0 : h);
        b->minw = b->kind == B_CELL ? MAX(w, mn + h) : w;
        b->maxw = b->kind == B_CELL ? MAX(w, mn + h) : w;
        return;
    }
    if (st->max_w.u == U_PX) { int m2 = rl(st->max_w, 0) + h; mx = MIN(mx + h, m2) - h; if (mx < mn) mx = mn; }
    b->minw = mn + h;
    b->maxw = mx + h;
    if (st->min_w.u == U_PX) { int w = rl(st->min_w, 0) + h; b->minw = MAX(b->minw, w); b->maxw = MAX(b->maxw, w); }
}

/* largura usada (caixa de borda) */
static int used_width(lay_t *L, box_t *b, int cw, bool shrink) {
    style_t *st = b->st;
    int h = hz(b);
    int avail = cw - (int)b->m[1] - (int)b->m[3];
    int w;
    if (b->kind == B_REPLACED) {
        int iw, ih;
        replaced_size(L, b, cw, &iw, &ih);
        b->iw = iw;
        b->ih = ih;
        return iw + h;
    }
    if (st->width.u == U_PX || st->width.u == U_PCT) {
        w = rl(st->width, cw);
        if (!st->border_box) w += h;
        if (b->kind == B_TABLE) { minmax(L, b); w = MAX(w, b->minw); }
    } else if (shrink || b->kind == B_TABLE) {
        minmax(L, b);
        w = MAX(b->minw, MIN(b->maxw, avail));
    } else w = avail;
    if (st->max_w.u == U_PX || st->max_w.u == U_PCT) {
        int mx = rl(st->max_w, cw) + (st->border_box ? 0 : h);
        if (w > mx) w = mx;
    }
    if (st->min_w.u == U_PX || st->min_w.u == U_PCT) {
        int mn = rl(st->min_w, cw) + (st->border_box ? 0 : h);
        if (w < mn) w = mn;
    }
    if (w < h) w = h;
    return w;
}

/* ============================================================ translação */
static void translate(box_t *b, int dx, int dy) {
    b->x += dx;
    b->y += dy;
    b->ob += dy;
    if (b->node && b->node->ay >= 0 && b->kind != B_LINES) b->node->ay += dy;
    if (b->kind == B_LINES) {
        for (int i = 0; i < b->nfrags; i++) {
            frag_t *f = &b->frags[i];
            f->x += dx; f->y += dy; f->base += dy;
            if (f->atom) translate(f->atom, dx, dy);
        }
        for (int i = 0; i < b->nlines; i++) { b->lines[i].y += dy; b->lines[i].base += dy; }
    }
    for (box_t *c = b->first; c; c = c->next) translate(c, dx, dy);
}

/* altura de conteúdo definida de um bloco de contenção, ou -1 (auto): px, ou % de outro definido; a raiz usa a janela */
static bool in_flexgrid(box_t *b) {
    box_t *q = b ? b->parent : NULL;
    while (q && (q->kind == B_LINES || q->is_anon)) q = q->parent;
    return q && q->st && (q->st->flex || q->st->grid);
}

static int cb_def_h(lay_t *L, box_t *p, int depth) {
    while (p && (p->kind == B_LINES || p->is_anon)) p = p->parent;
    if (p && p == L->fh_box) return L->fh;
    if (p && p->st && p->st->grid) return -1;   /* item de grid: a área do grid é o bloco de contenção */   /* item de flex/grid: o layout deles resolve */
    if (p && p->st && p->st->height.u != U_PX && in_flexgrid(p)) {
        /* item esticado de flex em linha, de uma linha só, com altura definida: a altura dele também é definida */
        box_t *fc = p->parent;
        while (fc && (fc->kind == B_LINES || fc->is_anon)) fc = fc->parent;
        style_t *fs = fc->st;
        int as = p->st->align_self ? p->st->align_self : fs->align_items;
        if (fs->flex && !fs->flex_col && !fs->flex_wrap && p->st->height.u == U_AUTO && (as == FA_AUTO || as == FA_STRETCH) &&
            !(p->st->margin[0].u == U_AUTO || p->st->margin[2].u == U_AUTO)) {
            int ch = cb_def_h(L, fc, depth + 1);
            if (ch < 0) return -1;
            return MAX(0, ch - (int)(p->m[0] + p->m[2]) - vt(p));
        }
        return -1;
    }
    if (!p) return L->d->vh > 0 ? L->d->vh : -1;
    if (depth > 64 || !p->st || p->kind == B_CELL || p->kind == B_ROW) return -1;
    style_t *st = p->st;
    int ph;
    if (st->height.u == U_PX) ph = rl(st->height, 0);
    else if (st->height.u == U_PCT && !p->abspos) { int b = cb_def_h(L, p->parent, depth + 1); if (b < 0) return -1; ph = rl(st->height, b); }
    else return -1;
    if (st->border_box) ph -= vt(p);
    return MAX(0, ph);
}

/* ============================================================ layout de linhas */
static void layout_block(lay_t *L, box_t *b, int x, int y, int w);

/* ------------------------------------------------------------ floats (CSS 2.1, 9.5) */
#define FL_NONE (-0x7fffffff)
/* faixa livre [lx, rx) entre os floats que cruzam [y, y+h); *ny = menor fundo entre eles, ou -1 se nenhum cruza */
static void fl_band(lay_t *L, int y, int h, int cx, int cw, int *lx, int *rx, int *ny) {
    *lx = cx;
    *rx = cx + cw;
    *ny = -1;
    if (h < 1) h = 1;
    for (int i = L->flo; i < L->nfl; i++) {
        struct flr *f = &L->fl[i];
        if (f->y >= y + h || f->y + f->h <= y || f->h <= 0) continue;
        if (f->x + f->w <= cx || f->x >= cx + cw) continue;
        if (f->side == 1) *lx = MAX(*lx, f->x + f->w);
        else *rx = MIN(*rx, f->x);
        int b = f->y + f->h;
        if (*ny < 0 || b < *ny) *ny = b;
    }
    if (*rx < *lx) *rx = *lx;
}

/* fundo mais baixo dos floats de um lado (bit 1 esquerda, bit 2 direita) */
static int fl_bottom(lay_t *L, int sides) {
    int b = FL_NONE;
    for (int i = L->flo; i < L->nfl; i++)
        if (sides & L->fl[i].side) b = MAX(b, L->fl[i].y + L->fl[i].h);
    return b;
}

static void fl_push(lay_t *L, int x, int y, int w, int h, int side) {
    if (L->nfl == L->cfl) {
        int nc = L->cfl ? L->cfl * 2 : 32;
        struct flr *g = kmalloc(sizeof(struct flr) * (usize)nc);
        if (!g) return;
        if (L->fl) { memcpy(g, L->fl, sizeof(struct flr) * (usize)L->nfl); kfree(L->fl); }
        L->fl = g;
        L->cfl = nc;
    }
    L->fl[L->nfl++] = (struct flr){x, y, w, h, (u8)side};
}

/* caixas que abrem um contexto de formatação próprio: floats de fora não entram, os de dentro ficam dentro */
static bool is_bfc(box_t *b) {
    style_t *st = b->st;
    return !b->parent || b->flt || b->abspos || b->inline_block || b->kind == B_CELL || b->kind == B_TABLE ||
           st->clip_overflow || st->bfc || st->flex || st->grid ||
           (b->parent && (b->parent->st->flex || b->parent->st->grid) && b->parent->kind == B_BLOCK);
}

static void translate(box_t *b, int dx, int dy);

/* posiciona um float: o mais alto possível (não acima dos anteriores), do seu lado, onde couber */
static void place_float(lay_t *L, box_t *c, int y, int cx, int cw) {
    metrics(c, cw);
    int w = used_width(L, c, cw, true);
    int ml = (int)c->m[3], mr = (int)c->m[1], mt = (int)c->m[0], mb = (int)c->m[2];
    layout_block(L, c, cx + ml, y + mt, w);
    int mw = w + ml + mr, mh = c->h + mt + mb;
    int fy = y;
    for (int i = L->flo; i < L->nfl; i++) fy = MAX(fy, L->fl[i].y);
    if (c->st->clear) { int cb = fl_bottom(L, c->st->clear); if (cb > fy) fy = cb; }
    int fx = c->flt == 1 ? cx : cx + cw - mw;
    for (int k = 0; k < 256; k++) {
        int lx, rx, ny;
        fl_band(L, fy, mh, cx, cw, &lx, &rx, &ny);
        if (ny < 0 || rx - lx >= mw || (lx == cx && rx == cx + cw)) { fx = c->flt == 1 ? lx : rx - mw; break; }
        if (ny <= fy) break;
        fy = ny;
    }
    translate(c, fx - cx, fy - y);   /* a partir da origem do layout: preserva o deslocamento de position: relative */
    fl_push(L, fx, fy, mw, mh, c->flt);
}

static int atom_layout(lay_t *L, box_t *a, int W) {
    metrics(a, W);
    int w = used_width(L, a, W, true);
    layout_block(L, a, 0, 0, w);
    return (int)a->m[3] + a->w + (int)a->m[1];
}

typedef struct {
    lay_t *L;
    box_t *lb;
    style_t *cst;
    int x0, W, y, fs;
    int bx, bW;     /* faixa do bloco; x0/W são a faixa da linha atual, menos os floats */
    int ny;         /* fundo do float mais próximo que estreita a linha (-1: nenhum) */
    int lf;         /* primeiro fragmento da linha atual */
    int lx;         /* posição x atual */
    bool has;
    int sasc, sdesc, slh;
} lctx2_t;

static void line_band(lctx2_t *C) {
    int lx, rx;
    fl_band(C->L, C->y, C->slh, C->bx, C->bW, &lx, &rx, &C->ny);
    C->x0 = lx;
    C->W = rx - lx;
}

/* baseline de uma caixa em bloco: a da última linha com conteúdo, em fluxo (CSS 2.1, 10.8.1); INT_MIN = nenhuma */
#define NO_BASE (-0x7fffffff)
static int last_line_base(box_t *b) {
    if (b->kind == B_LINES) {
        for (int i = b->nlines - 1; i >= 0; i--) if (b->lines[i].n > 0) return b->lines[i].base;
        return NO_BASE;
    }
    if (b->kind == B_REPLACED || b->kind == B_TABLE || (b->st && b->st->clip_overflow && b->parent)) return NO_BASE;
    int r = NO_BASE;
    for (box_t *c = b->first; c; c = c->next) {
        if (c->abspos || c->flt) continue;
        int v = last_line_base(c);
        if (v != NO_BASE) r = v;
    }
    return r;
}

static int first_line_base(box_t *b) {
    if (b->kind == B_LINES) {
        for (int i = 0; i < b->nlines; i++) if (b->lines[i].n > 0) return b->lines[i].base;
        return NO_BASE;
    }
    if (b->kind == B_REPLACED || b->kind == B_TABLE) return NO_BASE;
    for (box_t *c = b->first; c; c = c->next) {
        if (c->abspos || c->flt) continue;
        int v = first_line_base(c);
        if (v != NO_BASE) return v;
    }
    return NO_BASE;
}

/* distância do topo da caixa de margem do atômico até a baseline dele; o inline-block com overflow visível
   e linhas dentro usa a última linha; os outros, a borda de baixo da margem */
static int atom_ascent(box_t *a) {
    int ah = a->h + (int)a->m[0] + (int)a->m[2];
    if (a->kind == B_REPLACED || !a->st || a->st->clip_overflow || a->st->display != D_INLINE_BLOCK) return ah;
    int v = NO_BASE;
    if ((a->st->flex || a->st->grid) && a->kind == B_BLOCK) {
        /* contêiner flex/grid: a primeira baseline do item que alinha por baseline, senão do primeiro item */
        box_t *pick = NULL, *first = NULL;
        for (box_t *c = a->first; c; c = c->next) {
            if (c->abspos) continue;
            if (!first) { first = pick = c; }
            /* só a primeira linha flex: itens que começam antes do fim do primeiro (eixo cruzado) */
            else if (a->st->flex && !a->st->flex_col && c->y >= first->y + first->h) break;
            int as = c->st && c->st->align_self ? c->st->align_self : a->st->align_items;
            if (as == FA_BASELINE) { pick = c; break; }
        }
        if (pick) {
            v = first_line_base(pick);   /* sem linha: fica a borda de baixo da margem do contêiner */
        }
        if (v == NO_BASE) return ah;
        return v - a->y + (int)a->m[0];
    }
    for (box_t *c = a->first; c; c = c->next) {
        if (c->abspos || c->flt) continue;
        int w = last_line_base(c);
        if (w != NO_BASE) v = w;
    }
    if (a->kind == B_LINES) v = last_line_base(a);
    if (v == NO_BASE) return ah;
    return v - a->y + (int)a->m[0];
}

/* text-align efetivo: start/end viram left/right conforme direction */
static int ta_eff(const style_t *s) {
    if (s->align == TA_START) return s->rtl ? TA_RIGHT : TA_LEFT;
    if (s->align == TA_END) return s->rtl ? TA_LEFT : TA_RIGHT;
    return s->align;
}

static void finish_line(lctx2_t *C) {
    lay_t *L = C->L;
    int above = 0, below = 0, tbmax = 0;
    {
        int lead = C->slh - (C->sasc + C->sdesc);
        above = C->sasc + lead / 2;
        below = C->sdesc + lead - lead / 2;
    }
    for (int i = C->lf; i < L->nf; i++) {
        frag_t *f = &L->fr[i];
        if (f->atom) {
            box_t *a = f->atom;
            int ah = a->h + (int)a->m[0] + (int)a->m[2];
            int up = atom_ascent(a), dn = ah - up;
            if (dn < 0) dn = 0;
            if (a->st->valign == VA_MIDDLE) { int xh = (int)(f->st ? f->st->size * 0.3f : 5); up = ah / 2 + xh; dn = ah - up; if (dn < 0) { dn = 0; } }
            else if (a->st->valign == VA_TOP || a->st->valign == VA_BOTTOM) { tbmax = MAX(tbmax, ah); continue; }   /* depois, com a linha pronta */
            else if (a->st->valign == VA_TEXT_TOP) { up = MIN(ah, C->sasc); dn = ah - up; }
            above = MAX(above, up);
            below = MAX(below, dn);
            continue;
        }
        if (!f->t || !f->st) continue;
        style_t *st = f->st;
        int A = st_asc(st), D = st_desc(st);
        int lh = line_height_of(st, A, D);
        int lead = lh - (A + D);
        int shift = st->valign == VA_SUPER ? -(int)(st->size * 0.45f) : st->valign == VA_SUB ? (int)(st->size * 0.25f) : 0;
        above = MAX(above, A + lead / 2 - shift);
        below = MAX(below, D + lead - lead / 2 + shift);
    }
    /* top/bottom (CSS 2.1, 10.8): a linha cresce para baixo só o que faltar para caber a caixa */
    if (tbmax > above + below) below += tbmax - (above + below);
    int lh = above + below;
    int base = C->y + above;
    /* alinhamento */
    int dx = 0;
    int lw = C->lx;
    int ta = ta_eff(C->cst);
    if (ta == TA_CENTER) dx = (C->W - lw) / 2;
    else if (ta == TA_RIGHT) dx = C->W - lw;
    if (dx < 0) dx = 0;
    for (int i = C->lf; i < L->nf; i++) {
        frag_t *f = &L->fr[i];
        f->x += C->x0 + dx;
        if (f->atom) {
            box_t *a = f->atom;
            int ah = a->h + (int)a->m[0] + (int)a->m[2];
            int top = base - atom_ascent(a);
            if (a->st->valign == VA_MIDDLE) { int xh = (int)(f->st ? f->st->size * 0.3f : 5); top = base - (ah / 2 + xh); }
            else if (a->st->valign == VA_TOP || a->st->valign == VA_TEXT_TOP) top = C->y;
            else if (a->st->valign == VA_BOTTOM) top = C->y + lh - ah;
            f->y = top;
            f->h = ah;
            f->base = base;
            translate(a, f->x + (int)a->m[3] - a->x, top + (int)a->m[0] - a->y);
            continue;
        }
        style_t *st = f->st ? f->st : C->cst;
        int A = st_asc(st), D = st_desc(st);
        int shift = st->valign == VA_SUPER ? -(int)(st->size * 0.45f) : st->valign == VA_SUB ? (int)(st->size * 0.25f) : 0;
        f->base = base + shift;
        f->y = f->base - A;
        f->h = A + D;
    }
    line_t *ln = push_line(L);
    if (ln) { ln->y = C->y; ln->h = lh; ln->first = C->lf - C->fs; ln->n = L->nf - C->lf; ln->base = base; }
    C->y += lh;
    C->lf = L->nf;
    C->lx = 0;
    C->has = false;
    line_band(C);
}

static void place_frag(lctx2_t *C, item_t *it, const char *t, int len, int w) {
    frag_t *f = push_frag(C->L);
    if (!f) return;
    f->x = C->lx;
    f->w = w;
    f->t = t;
    f->len = len;
    f->st = it->st;
    f->node = it->node;
    f->bg = it->bg;
    f->atom = it->kind == IT_ATOM ? it->atom : NULL;
    C->lx += w;
    C->has = true;
}

static void layout_lines(lay_t *L, box_t *lb, int x, int y, int W, style_t *cst) {
    lb->x = x;
    lb->y = y;
    lb->w = W;
    lctx2_t C = {0};
    C.L = L;
    C.lb = lb;
    C.cst = cst;
    C.x0 = x;
    C.W = W;
    C.y = y;
    C.fs = L->nf;
    C.lf = L->nf;
    int ls = L->nl;
    C.sasc = st_asc(cst);
    C.sdesc = st_desc(cst);
    C.slh = line_height_of(cst, C.sasc, C.sdesc);
    C.lx = rl(cst->indent, W);
    C.bx = x;
    C.bW = W;
    line_band(&C);
    int pend = 0;
    int ob = y;
    item_t *its = lb->items;
    int n = lb->nitems;
    for (int i = 0; i < n;) {
        item_t *it = &its[i];
        if (it->kind == IT_SPACE) { if (C.has) { pend = it->w; } i++; continue; }
        if (it->kind == IT_BREAK) { finish_line(&C); pend = 0; i++; continue; }
        if (it->kind == IT_ANCHOR) { if (it->node) it->node->ay = C.y; i++; continue; }
        /* unidade inquebrável */
        int j = i, uw = 0;
        do {
            item_t *x2 = &its[j];
            if (x2->kind == IT_ATOM) uw += atom_layout(L, x2->atom, W);
            else uw += x2->w;
            j++;
        } while (j < n && (its[j].glue || its[j].kind == IT_ANCHOR) && its[j].kind != IT_BREAK && its[j].kind != IT_ANCHOR);
        if (C.has && C.lx + pend + uw > C.W) { finish_line(&C); pend = 0; }
        /* linha vazia estreitada por floats onde a unidade não cabe: desce até o fim do float mais próximo */
        for (int g = 0; !C.has && uw > C.W && C.W < C.bW && C.ny > C.y && g < 64; g++) { C.y = C.ny; line_band(&C); }
        if (C.has && pend) {
            if (L->nf > C.lf) L->fr[L->nf - 1].sp = pend;
            C.lx += pend;
        }
        pend = 0;
        /* palavra longa demais: quebra por caracteres */
        if (!C.has && uw > C.W && C.W > 24 && j == i + 1 && it->kind == IT_WORD && it->st->ws != WS_PRE && it->st->ws != WS_NOWRAP) {
            const char *t = it->t;
            int len = it->len;
            while (len > 0) {
                int k = 0, wk = 0;
                while (k < len) {
                    int nk = k + 1;
                    while (nk < len && ((u8)t[nk] & 0xC0) == 0x80) nk++;
                    int wn = text_w(it->st, t, nk);
                    if (wn > C.W - C.lx && k > 0) break;
                    k = nk;
                    wk = wn;
                }
                place_frag(&C, it, t, k, wk);
                t += k;
                len -= k;
                if (len > 0) finish_line(&C);
            }
            i = j;
            continue;
        }
        for (int k = i; k < j; k++) {
            item_t *x2 = &its[k];
            if (x2->kind == IT_ATOM) {
                box_t *a = x2->atom;
                place_frag(&C, x2, NULL, 0, (int)a->m[3] + a->w + (int)a->m[1]);
            } else if (x2->kind == IT_SPACE) {
                if (L->nf > C.lf) L->fr[L->nf - 1].sp = x2->w;
                C.lx += x2->w;
            } else if (x2->kind == IT_ANCHOR) {
                if (x2->node) x2->node->ay = C.y;
            } else place_frag(&C, x2, x2->kind == IT_WORD ? x2->t : NULL, x2->kind == IT_WORD ? x2->len : 0, x2->w);
        }
        i = j;
    }
    if (C.has || L->nf > C.lf) finish_line(&C);
    lb->h = C.y - y;
    /* copia para o arena */
    int nfr = L->nf - C.fs, nln = L->nl - ls;
    if (nfr > 0) {
        lb->frags = arena_alloc(L->a, sizeof(frag_t) * (usize)nfr);
        if (lb->frags) memcpy(lb->frags, L->fr + C.fs, sizeof(frag_t) * (usize)nfr);
        lb->nfrags = lb->frags ? nfr : 0;
    }
    if (nln > 0) {
        lb->lines = arena_alloc(L->a, sizeof(line_t) * (usize)nln);
        if (lb->lines) memcpy(lb->lines, L->ln + ls, sizeof(line_t) * (usize)nln);
        lb->nlines = lb->lines ? nln : 0;
    }
    for (int i = 0; i < lb->nfrags; i++) {
        frag_t *f = &lb->frags[i];
        if (f->atom) ob = MAX(ob, f->atom->ob);
        ob = MAX(ob, f->y + f->h);
    }
    lb->ob = MAX(ob, y + lb->h);
    L->nf = C.fs;
    L->nl = ls;
}

/* ============================================================ blocos */
static int layout_table(lay_t *L, box_t *t, int x, int y, int cw);

/* ------------------------------------------------------------ colapso de margens (CSS 2.1, 8.3.1)
 * Um conjunto de margens adjacentes vale a maior positiva mais a menor negativa. A margem de cima de um bloco sem
 * borda nem padding em cima colapsa com a do primeiro filho; a de baixo, com a do último quando a altura é automática;
 * um bloco vazio deixa as duas margens dele colapsarem juntas, e com as dos vizinhos. */
typedef struct { int p, n; } mset_t;
static mset_t ms_of(int m) { mset_t r = { m > 0 ? m : 0, m < 0 ? m : 0 }; return r; }
static mset_t ms_join(mset_t a, mset_t b) { mset_t r = { MAX(a.p, b.p), MIN(a.n, b.n) }; return r; }
static int ms_val(mset_t a) { return a.p + a.n; }

static bool mc_auto_h(style_t *st) {
    return st->height.u != U_PX && st->height.u != U_PCT && !(st->min_h.u == U_PX && st->min_h.v > 0);
}
static bool mc_top(box_t *b) { return b->kind == B_BLOCK && !is_bfc(b) && b->b[0] == 0 && b->p[0] == 0 && !b->st->clear; }
static bool mc_bottom(box_t *b) { return b->kind == B_BLOCK && !is_bfc(b) && b->b[2] == 0 && b->p[2] == 0 && mc_auto_h(b->st); }

static bool lines_empty(box_t *b) {
    for (int i = 0; i < b->nitems; i++) if (b->items[i].kind != IT_SPACE && b->items[i].kind != IT_ANCHOR) return false;
    return true;
}

/* bloco sem conteúdo no fluxo e sem nada que separe as margens de cima e de baixo */
static bool mc_empty(box_t *b, int cw, int depth) {
    if (b->kind == B_LINES) return lines_empty(b);
    if (b->kind != B_BLOCK || depth > 64) return false;
    metrics(b, cw);
    if (!mc_top(b) || !mc_bottom(b) || b->b[2] != 0 || b->p[2] != 0) return false;
    for (box_t *k = b->first; k; k = k->next) {
        if (k->abspos || k->flt) continue;
        if (!mc_empty(k, cw, depth + 1)) return false;
    }
    return true;
}

static mset_t m_bottom(box_t *c, int cw, int depth);

/* margem de cima efetiva: a do bloco com as dos primeiros filhos que colapsam com ela */
static mset_t m_top(box_t *c, int cw, int depth) {
    if (c->kind == B_LINES) return ms_of(0);
    metrics(c, cw);
    mset_t r = ms_of((int)c->m[0]);
    if (depth > 64 || !mc_top(c)) return r;
    int icw = MAX(0, cw - hz(c) - (int)(c->m[1] + c->m[3]));
    for (box_t *k = c->first; k; k = k->next) {
        if (k->abspos || k->flt) continue;
        if (k->kind == B_LINES) { if (lines_empty(k)) continue; return r; }
        r = ms_join(r, m_top(k, icw, depth + 1));
        if (!mc_empty(k, icw, depth + 1)) return r;
        r = ms_join(r, m_bottom(k, icw, depth + 1));
    }
    return r;
}

/* margem de baixo efetiva: a do bloco com as dos últimos filhos que colapsam com ela */
static mset_t m_bottom(box_t *c, int cw, int depth) {
    if (c->kind == B_LINES) return ms_of(0);
    metrics(c, cw);
    mset_t r = ms_of((int)c->m[2]);
    if (depth > 64 || !mc_bottom(c)) return r;
    int icw = MAX(0, cw - hz(c) - (int)(c->m[1] + c->m[3]));
    box_t *ks[64];
    int nk = 0;
    for (box_t *k = c->first; k; k = k->next) {
        if (k->abspos || k->flt) continue;
        if (nk == 64) memmove(ks, ks + 32, sizeof(box_t *) * 32), nk = 32;   /* só os últimos importam */
        ks[nk++] = k;
    }
    while (nk > 0) {
        box_t *k = ks[--nk];
        if (k->kind == B_LINES) { if (lines_empty(k)) continue; return r; }
        r = ms_join(r, m_bottom(k, icw, depth + 1));
        if (!mc_empty(k, icw, depth + 1)) return r;
        r = ms_join(r, m_top(k, icw, depth + 1));
    }
    return r;
}

/* guarda uma caixa fora do fluxo com a posição estática (relativa ao pai, que ainda pode ser deslocado) */
static void abs_defer(lay_t *L, box_t *parent, box_t *c, int x, int y) {
    c->sx = x - parent->x;
    c->sy = y - parent->y;
    c->x = x; c->y = y; c->w = 0; c->h = 0; c->ob = y;
    if (L->nabs == L->cabs) {
        int nc = L->cabs ? L->cabs * 2 : 64;
        box_t **g = kmalloc(sizeof(box_t *) * (usize)nc);
        if (!g) return;
        if (L->abs) { memcpy(g, L->abs, sizeof(box_t *) * (usize)L->nabs); kfree(L->abs); }
        L->abs = g;
        L->cabs = nc;
    }
    L->abs[L->nabs++] = c;
}

static int layout_children(lay_t *L, box_t *b, int cx, int cy, int cw, int *obp) {
    int y = cy, ob = cy;
    mset_t pend = { 0, 0 };          /* margens adjacentes ainda não aplicadas */
    bool absorb = mc_top(b);         /* as margens do começo já foram somadas à do próprio b, lá no pai */
    for (box_t *c = b->first; c; c = c->next) {
        int pv = absorb ? 0 : ms_val(pend);
        if (c->abspos) { abs_defer(L, b, c, cx, y + (pv > 0 ? pv : 0)); continue; }
        if (c->flt) {
            place_float(L, c, y + (pv > 0 ? pv : 0), cx, cw);
            ob = MAX(ob, c->ob);
            continue;
        }
        if (c->kind == B_LINES) {
            if (lines_empty(c)) { layout_lines(L, c, cx, y + (pv > 0 ? pv : 0), cw, b->st); ob = MAX(ob, c->ob); continue; }
            y += pv;
            pend = ms_of(0);
            absorb = false;
            layout_lines(L, c, cx, y, cw, b->st);
            y += c->h;
            ob = MAX(ob, c->ob);
            continue;
        }
        metrics(c, cw);
        mset_t mtop = m_top(c, cw, 0);
        if (mc_empty(c, cw, 0)) {
            /* bloco vazio: as margens passam por ele; a caixa fica onde estaria a borda de cima */
            pend = ms_join(pend, ms_join(mtop, m_bottom(c, cw, 0)));
            int w = used_width(L, c, cw, c->inline_block);
            layout_block(L, c, cx + (int)c->m[3], y + (absorb ? 0 : ms_val(ms_join(ms_of(pv), mtop))), w);
            ob = MAX(ob, c->ob);
            continue;
        }
        y += absorb ? 0 : ms_val(ms_join(pend, mtop));
        absorb = false;
        if (c->st->clear && L->nfl > L->flo) { int cb = fl_bottom(L, c->st->clear); if (cb > y) y = cb; }
        /* bloco com contexto próprio (tabela, overflow, flow-root, imagem) não passa por baixo dos floats: fica ao lado */
        int bx = cx, bw = cw;
        if (L->nfl > L->flo && (c->kind == B_TABLE || c->kind == B_REPLACED || is_bfc(c))) {
            for (int k = 0; k < 256; k++) {
                int lx, rx, ny;
                fl_band(L, y, 1, cx, cw, &lx, &rx, &ny);
                if (ny < 0) break;
                int mh = (int)(c->m[1] + c->m[3]), need;
                if (c->kind == B_REPLACED || c->st->width.u == U_PX) need = used_width(L, c, rx - lx, c->inline_block) + mh;
                else { minmax(L, c); need = c->minw + mh; }
                if (rx - lx >= need) { bx = lx; bw = rx - lx; break; }
                if (ny <= y) break;
                y = ny;
            }
        }
        int w = used_width(L, c, bw, c->inline_block);
        int ml = (int)c->m[3] + (bx - cx);
        int freew = bw - w - (int)c->m[3] - (int)c->m[1];
        if (freew > 0) {
            bool al = c->st->margin[3].u == U_AUTO, ar = c->st->margin[1].u == U_AUTO;
            if (al && ar) ml += freew / 2;
            else if (al) ml += freew;
            else if (b->st->center_block && (c->kind == B_TABLE || c->st->width.u != U_AUTO || c->kind == B_REPLACED)) ml += freew / 2;
            else if (ta_eff(b->st) == TA_CENTER && c->kind == B_REPLACED) ml += freew / 2;
            else if (ta_eff(b->st) == TA_RIGHT && c->kind == B_REPLACED) ml += freew;
            else if (b->st->rtl) ml += freew;   /* superdeterminado (10.3.3): em rtl a margem esquerda absorve */
        } else if (freew < 0 && b->st->rtl) ml += freew;
        layout_block(L, c, cx + ml, y, w);
        y += c->h;
        pend = m_bottom(c, cw, 0);
        ob = MAX(ob, c->ob);
    }
    /* a margem de baixo do último filho fica dentro de b, a não ser que colapse com a do próprio b */
    if (!absorb && !mc_bottom(b)) { int pv = ms_val(pend); y += pv > 0 ? pv : 0; }
    *obp = ob;
    return y - cy;
}


/* ============================================================ flexbox (CSS Flexible Box Layout, seção 9)
 * Cada filho do container é um item: elementos viram caixas de bloco no estilo (blockification) e o texto solto vira
 * uma caixa de linhas anônima. As medidas de um item são da caixa de borda; as margens ficam à parte. */
typedef struct {
    box_t *b;
    style_t *st;            /* NULL: linhas anônimas (valores iniciais de item) */
    int idx;
    float base, hyp, minm, maxm, target, grow, shrink;
    bool frozen;
    float mm0, mm1;         /* margens no eixo principal (início, fim) */
    bool am0, am1;          /* margens auto no eixo principal */
} fitem_t;

#define FBIG 1e7f

/* mínimo de conteúdo de um item (min-content), sem a largura declarada que o minmax considera */
static int content_minw(lay_t *L, box_t *c) {
    minmax(L, c);
    if (c->kind != B_BLOCK || (c->st->width.u != U_PX && c->st->width.u != U_PCT)) return c->minw;
    int mn = 0;
    for (box_t *k = c->first; k; k = k->next) {
        minmax(L, k);
        int m = k->kind != B_LINES ? pxo(k->st->margin[1]) + pxo(k->st->margin[3]) : 0;
        mn = MAX(mn, k->minw + m);
    }
    return mn + hz(c);
}

static int fitem_align(box_t *fc, fitem_t *it) {
    int a = it->st ? it->st->align_self : FA_AUTO;
    return a == FA_AUTO ? fc->st->align_items : a;
}

/* resolve os tamanhos flexíveis de uma linha (9.7): avail = espaço do eixo principal menos margens e gaps */
static void flex_resolve(fitem_t *v, int n, float avail) {
    float sum = 0;
    for (int i = 0; i < n; i++) sum += v[i].hyp;
    bool growing = sum < avail;
    for (int i = 0; i < n; i++) {
        fitem_t *it = &v[i];
        it->target = it->hyp;
        it->frozen = (growing ? it->grow == 0 : it->shrink == 0) || (growing && it->base > it->hyp) ||
                     (!growing && it->base < it->hyp);
    }
    float initial = avail;
    for (int i = 0; i < n; i++) initial -= v[i].frozen ? v[i].target : v[i].base;
    for (int iter = 0; iter < 16; iter++) {
        float rem = avail, fsum = 0;
        int open = 0;
        for (int i = 0; i < n; i++) {
            if (v[i].frozen) { rem -= v[i].target; continue; }
            rem -= v[i].base;
            fsum += growing ? v[i].grow : v[i].shrink;
            open++;
        }
        if (!open) break;
        if (fsum < 1) { float f = initial * fsum; if ((f < 0 ? -f : f) < (rem < 0 ? -rem : rem)) rem = f; }
        float ssum = 0;
        if (!growing) for (int i = 0; i < n; i++) if (!v[i].frozen) ssum += v[i].shrink * v[i].base;
        float viol = 0;
        for (int i = 0; i < n; i++) {
            fitem_t *it = &v[i];
            if (it->frozen) continue;
            float t = it->base;
            if (growing) { if (fsum > 0) t += rem * it->grow / fsum; }
            else if (ssum > 0) t += rem * (it->shrink * it->base) / ssum;
            float c = t;
            if (c > it->maxm) c = it->maxm;
            if (c < it->minm) c = it->minm;
            if (c < 0) c = 0;
            viol += c - t;
            it->target = c;
        }
        if (viol == 0) { for (int i = 0; i < n; i++) v[i].frozen = true; break; }
        for (int i = 0; i < n; i++) {
            fitem_t *it = &v[i];
            if (it->frozen) continue;
            if (viol > 0 && it->target == it->minm) it->frozen = true;
            if (viol < 0 && it->target == it->maxm) it->frozen = true;
        }
    }
}

/* distribui o espaço livre do eixo principal: margens auto primeiro, depois justify-content.
 * pos recebe o deslocamento de cada item a partir do início do eixo (já com a margem inicial). */
static void flex_main_pos(style_t *fst, fitem_t *v, int n, float space, float gap, float *pos) {
    float used = 0;
    int autos = 0;
    for (int i = 0; i < n; i++) { used += v[i].target + v[i].mm0 + v[i].mm1; autos += v[i].am0 + v[i].am1; }
    used += gap * (float)(n > 0 ? n - 1 : 0);
    float freesp = space - used;
    float lead = 0, between = 0, am = 0;
    if (autos && freesp > 0) { am = freesp / (float)autos; freesp = 0; }
    switch (fst->justify) {
    case FJ_END: lead = freesp; break;
    case FJ_CENTER: lead = freesp / 2; break;
    case FJ_BETWEEN: if (freesp > 0 && n > 1) between = freesp / (float)(n - 1); break;
    case FJ_AROUND: if (freesp > 0) { between = freesp / (float)n; lead = between / 2; } else lead = freesp / 2; break;
    case FJ_EVENLY: if (freesp > 0) { between = freesp / (float)(n + 1); lead = between; } else lead = freesp / 2; break;
    default: break;
    }
    float p = lead;
    for (int i = 0; i < n; i++) {
        p += v[i].mm0 + (v[i].am0 ? am : 0);
        pos[i] = p;
        p += v[i].target + v[i].mm1 + (v[i].am1 ? am : 0) + gap + between;
    }
}

static void flex_place(lay_t *L, box_t *fc, box_t *c, int x, int y, int w) {
    if (c->kind == B_LINES) layout_lines(L, c, x, y, w, fc->st);
    else layout_block(L, c, x, y, w);
}

/* altura do conteúdo do container; *obp recebe o limite inferior do transbordo */
static int layout_flex(lay_t *L, box_t *b, int cx, int cy, int cw, int *obp) {
    style_t *fst = b->st;
    int n = 0;
    for (box_t *c = b->first; c; c = c->next) { if (c->abspos) abs_defer(L, b, c, cx, cy); else n++; }
    *obp = cy;
    if (!n) return 0;
    fitem_t *v = kcalloc((usize)n, sizeof(fitem_t));
    float *pos = kcalloc((usize)n, sizeof(float));
    if (!v || !pos) { kfree(v); kfree(pos); return layout_children(L, b, cx, cy, cw, obp); }
    int k = 0;
    for (box_t *c = b->first; c; c = c->next) {
        if (c->abspos) continue;
        v[k].b = c;
        v[k].st = c->kind == B_LINES ? NULL : c->st;
        v[k].idx = k;
        k++;
    }
    /* order (estável) */
    for (int i = 1; i < n; i++) {
        fitem_t t = v[i];
        int o = t.st ? t.st->order : 0, j = i - 1;
        while (j >= 0 && (v[j].st ? v[j].st->order : 0) > o) { v[j + 1] = v[j]; j--; }
        v[j + 1] = t;
    }
    bool col = fst->flex_col;
    float gmain = col ? fst->gap_row : fst->gap_col, gcross = col ? fst->gap_col : fst->gap_row;
    int defh = -1;   /* altura definida do conteúdo do container */
    if (fst->height.u == U_PX) { defh = rl(fst->height, 0); if (fst->border_box) defh -= vt(b); if (defh < 0) defh = 0; }
    int ob = cy;
    int total;

    if (!col) {
        /* ---- linha: tamanho base e hipotético de cada item */
        for (int i = 0; i < n; i++) {
            fitem_t *it = &v[i];
            box_t *c = it->b;
            style_t *st = it->st;
            metrics(c, cw);
            int h = hz(c);
            it->mm0 = c->m[3]; it->mm1 = c->m[1];
            it->am0 = st && st->margin[3].u == U_AUTO;
            it->am1 = st && st->margin[1].u == U_AUTO;
            it->grow = st ? st->grow : 0;
            it->shrink = st ? st->shrink : 1;
            bool wdef = st && (st->width.u == U_PX || st->width.u == U_PCT);
            if (st && (st->basis.u == U_PX || st->basis.u == U_PCT) && c->kind != B_REPLACED)
                it->base = (float)(rl(st->basis, cw) + (st->border_box ? 0 : h));
            else if (wdef || c->kind == B_REPLACED) it->base = (float)used_width(L, c, cw, true);
            else { minmax(L, c); it->base = (float)c->maxw; }
            if (st && (st->min_w.u == U_PX || st->min_w.u == U_PCT) && rl(st->min_w, cw) > 0)
                it->minm = (float)(rl(st->min_w, cw) + (st->border_box ? 0 : h));
            else if (st && st->clip_overflow) it->minm = 0;
            else {
                /* mínimo automático (CSS Flexbox 4.5): o min-content, limitado pela largura declarada (não pela base) */
                it->minm = (float)content_minw(L, c);
                if (wdef && c->kind != B_REPLACED) {
                    float sw = (float)(rl(st->width, cw) + (st->border_box ? 0 : h));
                    if (sw < it->minm) it->minm = sw;
                } else if (c->kind == B_REPLACED && it->base < it->minm) it->minm = it->base;
            }
            it->maxm = st && (st->max_w.u == U_PX || st->max_w.u == U_PCT) ? (float)(rl(st->max_w, cw) + (st->border_box ? 0 : h)) : FBIG;
            if (it->maxm < it->minm) it->maxm = it->minm;
            it->hyp = it->base < it->minm ? it->minm : it->base > it->maxm ? it->maxm : it->base;
        }
        /* ---- linhas (wrap) e layout de cada uma */
        int y = cy, s = 0;
        int nlines = 0;
        while (s < n) {
            int e = s + 1;
            if (fst->flex_wrap) {
                float acc = v[s].hyp + v[s].mm0 + v[s].mm1;
                while (e < n) {
                    float nx = acc + gmain + v[e].hyp + v[e].mm0 + v[e].mm1;
                    if (nx > (float)cw + 0.5f) break;
                    acc = nx;
                    e++;
                }
            } else e = n;
            int cnt = e - s;
            float avail = (float)cw - gmain * (float)(cnt - 1);
            for (int i = s; i < e; i++) avail -= v[i].mm0 + v[i].mm1;
            flex_resolve(v + s, cnt, avail);
            flex_main_pos(fst, v + s, cnt, (float)cw, gmain, pos + s);
            if (nlines) y += (int)gcross;
            int cross = 0;
            for (int i = s; i < e; i++) {
                fitem_t *it = &v[i];
                box_t *c = it->b;
                int w = (int)(it->target + 0.5f);
                int x = fst->flex_rev ? cx + cw - (int)(pos[i] + 0.5f) - w : cx + (int)(pos[i] + 0.5f);
                flex_place(L, b, c, x, y + (int)c->m[0], w);
                cross = MAX(cross, c->h + (int)c->m[0] + (int)c->m[2]);
            }
            /* linha única com altura definida: a linha ocupa o container todo */
            if (!fst->flex_wrap && defh >= 0) cross = defh;
            /* linha única: a altura do container (com min-height/max-height) é o tamanho cruzado da linha (Flexbox 9.4,
             * passo 15), então o alinhamento já conta com o min-height */
            else if (!fst->flex_wrap) {
                if (fst->min_h.u == U_PX) { int mh = rl(fst->min_h, 0) - (fst->border_box ? vt(b) : 0); if (mh > cross) cross = mh; }
                if (fst->max_h.u == U_PX) { int xh = rl(fst->max_h, 0) - (fst->border_box ? vt(b) : 0); if (xh >= 0 && xh < cross) cross = xh; }
            }
            for (int i = s; i < e; i++) {
                fitem_t *it = &v[i];
                box_t *c = it->b;
                int outer = c->h + (int)c->m[0] + (int)c->m[2];
                int extra = cross - outer;
                bool amt = it->st && it->st->margin[0].u == U_AUTO, amb = it->st && it->st->margin[2].u == U_AUTO;
                int a = fitem_align(b, it);
                int dy = 0;
                if (amt || amb) dy = extra <= 0 ? 0 : amt && amb ? extra / 2 : amt ? extra : 0;
                else if (a == FA_STRETCH) {
                    if ((!it->st || it->st->height.u == U_AUTO) && extra > 0 && c->kind != B_REPLACED) { c->h += extra; c->ob = MAX(c->ob, c->y + c->h); }
                } else if (a == FA_END) dy = extra;
                else if (a == FA_CENTER) dy = extra / 2;
                if (dy) translate(c, 0, dy);
                ob = MAX(ob, c->ob);
            }
            y += cross;
            nlines++;
            s = e;
        }
        total = y - cy;
    } else {
        /* ---- coluna: a largura vem do eixo cruzado; a altura natural é o tamanho base */
        for (int i = 0; i < n; i++) {
            fitem_t *it = &v[i];
            box_t *c = it->b;
            style_t *st = it->st;
            metrics(c, cw);
            it->mm0 = c->m[0]; it->mm1 = c->m[2];
            it->am0 = st && st->margin[0].u == U_AUTO;
            it->am1 = st && st->margin[2].u == U_AUTO;
            it->grow = st ? st->grow : 0;
            it->shrink = st ? st->shrink : 1;
            int a = fitem_align(b, it);
            bool amh = st && (st->margin[1].u == U_AUTO || st->margin[3].u == U_AUTO);
            int w;
            if (c->kind == B_LINES) w = cw;
            else if (a == FA_STRETCH && !amh && st->width.u == U_AUTO && c->kind != B_REPLACED) w = used_width(L, c, cw, false);
            else w = used_width(L, c, cw, true);
            flex_place(L, b, c, 0, 0, w);
            float nat = (float)c->h;
            if (st && st->basis.u == U_PX) it->base = st->basis.v + (st->border_box ? 0 : (float)vt(c));
            else if (st && st->basis.u == U_PCT && defh >= 0) it->base = (float)rl(st->basis, defh) + (st->border_box ? 0 : (float)vt(c));
            else it->base = nat;
            if (st && st->min_h.u == U_PX && st->min_h.v > 0) it->minm = st->min_h.v + (st->border_box ? 0 : (float)vt(c));
            else if (st && st->clip_overflow) it->minm = 0;
            else if (st && st->height.u == U_PX) {
                /* altura declarada: o mínimo automático é o menor entre o conteúdo e ela */
                float cont = (float)MAX(0, c->ob - c->y);
                it->minm = MIN(cont, nat);
            } else it->minm = nat;
            it->maxm = FBIG;
            it->hyp = it->base < it->minm ? it->minm : it->base;
        }
        float space;
        if (defh >= 0) {
            float avail = (float)defh - gmain * (float)(n - 1);
            for (int i = 0; i < n; i++) avail -= v[i].mm0 + v[i].mm1;
            flex_resolve(v, n, avail);
            space = (float)defh;
        } else {
            space = 0;
            for (int i = 0; i < n; i++) { v[i].target = v[i].hyp; space += v[i].hyp + v[i].mm0 + v[i].mm1; }
            space += gmain * (float)(n - 1);
        }
        flex_main_pos(fst, v, n, space, gmain, pos);
        for (int i = 0; i < n; i++) {
            fitem_t *it = &v[i];
            box_t *c = it->b;
            int t = (int)(it->target + 0.5f);
            if (c->kind == B_BLOCK && defh >= 0 && t != c->h) {
                /* tamanho principal flexionado num contêiner definido é definido: refaz os filhos com height em % */
                bool pct = false;
                for (box_t *k = c->first; k && !pct; k = k->next) pct = k->st && k->kind != B_LINES && k->st->height.u == U_PCT;
                if (pct) {
                    box_t *ob0 = L->fh_box; int of0 = L->fh;
                    L->fh_box = c; L->fh = MAX(0, t - vt(c));
                    flex_place(L, b, c, c->x, c->y, c->w);
                    L->fh_box = ob0; L->fh = of0;
                }
            }
            if (c->kind != B_REPLACED) { c->h = t; c->ob = MAX(c->ob, c->y + c->h); }
            int yy = fst->flex_rev ? (int)(space - pos[i] + 0.5f) - t : (int)(pos[i] + 0.5f);
            int ow = c->w + (int)c->m[1] + (int)c->m[3];
            int extra = cw - ow;
            int a = fitem_align(b, it);
            bool aml = it->st && it->st->margin[3].u == U_AUTO, amr = it->st && it->st->margin[1].u == U_AUTO;
            int dx = (int)c->m[3];
            if (extra > 0) {
                if (aml || amr) dx += aml && amr ? extra / 2 : aml ? extra : 0;
                else if (a == FA_END) dx += extra;
                else if (a == FA_CENTER) dx += extra / 2;
            }
            translate(c, cx + dx - c->x, cy + yy - c->y);
            ob = MAX(ob, c->ob);
        }
        total = (int)(space + 0.5f);
    }
    kfree(v);
    kfree(pos);
    *obp = MAX(ob, cy + total);
    return total;
}


/* ============================================================ grid (CSS Grid Layout 1)
 * Posicionamento: áreas nomeadas, linhas (inclusive negativas e span) e colocação automática por linha.
 * Trilhas: comprimento, %, fr, auto, min/max-content, minmax(), fit-content() e repeat(auto-fill/auto-fit).
 * Simplificações: itens que cruzam várias trilhas automáticas só contam para a altura das linhas; grid-auto-flow
 * column e dense seguem a ordem por linha. */
#define GMAXC 64
#define GMAXR 2048

typedef struct { box_t *b; int r0, r1, c0, c1; int h, mt, mb, ml, mr; } gitem_t;

static int g_def(len_t l, int avail) {
    if (l.u == U_PX) return (int)l.v;
    if (l.u == U_PCT) return avail >= 0 ? (int)(l.cx ? css_calc_resolve(l.cx, (float)avail) : l.v * avail / 100.0f + l.px) : -1;
    return -1;
}

/* expande o repeat() automático para o espaço disponível */
static int grid_expand(const gtmpl_t *g, int avail, float gap, gtrack_t *out, int cap) {
    if (!g->n) return 0;
    if (!g->rep_mode) { int n = MIN(g->n, cap); memcpy(out, g->t, sizeof(gtrack_t) * (usize)n); return n; }
    int fixed = 0, per = 0;
    for (int i = 0; i < g->n; i++) {
        gtrack_t t = g->t[i];
        int s = g_def(t.mx, avail);
        if (s < 0) s = g_def(t.mn, avail);
        if (s < 0) s = 0;
        if (i >= g->rep_at && i < g->rep_at + g->rep_n) per += s;
        else fixed += s + (int)gap;
    }
    int k = 1;
    if (per > 0 && avail > 0) {
        k = (int)((avail - fixed + gap) / (per + gap * g->rep_n));
        if (k < 1) k = 1;
    }
    int n = 0;
    for (int i = 0; i < g->rep_at && n < cap; i++) out[n++] = g->t[i];
    for (int r = 0; r < k; r++) for (int i = 0; i < g->rep_n && n < cap; i++) out[n++] = g->t[g->rep_at + i];
    for (int i = g->rep_at + g->rep_n; i < g->n && n < cap; i++) out[n++] = g->t[i];
    return n;
}

/* faixa [a, b) de uma linha de posicionamento num eixo com n trilhas explícitas; false se for auto */
static bool grid_resolve(const gline_t *l, const char **areas, int ar, int ac, bool col, int n, int *a, int *b) {
    if (l->name && areas) {
        int lo = 1 << 20, hi = -1;
        for (int r = 0; r < ar; r++) for (int k = 0; k < ac; k++) {
            const char *nm = areas[r * ac + k];
            if (!nm || strcmp(nm, l->name)) continue;
            int i = col ? k : r;
            lo = MIN(lo, i);
            hi = MAX(hi, i);
        }
        if (hi >= 0) { *a = lo; *b = hi + 1; return true; }
    }
    int span = l->span > 0 ? l->span : 1;
    if (!l->s && !l->e) return false;
    int s = l->s > 0 ? l->s - 1 : l->s < 0 ? n + 1 + l->s : -1;
    int e = l->e > 0 ? l->e - 1 : l->e < 0 ? n + 1 + l->e : -1;
    if (s >= 0 && e >= 0) { if (e < s) { int t = s; s = e; e = t; } if (e == s) e = s + 1; }
    else if (s >= 0) e = s + span;
    else { s = e - span; }
    if (s < 0) { e -= s; s = 0; }
    *a = s;
    *b = e;
    return true;
}

static int layout_grid(lay_t *L, box_t *b, int cx, int cy, int cw, int *obp) {
    style_t *gs = b->st;
    float cgap = gs->gap_col, rgap = gs->gap_row;
    *obp = cy;
    int ni = 0;
    for (box_t *c = b->first; c; c = c->next) { if (c->abspos) abs_defer(L, b, c, cx, cy); else ni++; }
    if (!ni) return 0;
    gitem_t *it = kcalloc((usize)ni, sizeof(gitem_t));
    gtrack_t *ct = kmalloc(sizeof(gtrack_t) * GMAXC), *rt = kmalloc(sizeof(gtrack_t) * GMAXR);
    u8 *occ = kcalloc(GMAXR, GMAXC);
    int *cwid = kcalloc(GMAXC, sizeof(int)), *rhei = kcalloc(GMAXR, sizeof(int));
    if (!it || !ct || !rt || !occ || !cwid || !rhei) { kfree(it); kfree(ct); kfree(rt); kfree(occ); kfree(cwid); kfree(rhei); return 0; }

    /* trilhas explícitas */
    int nc = grid_expand(&gs->gcols, cw, cgap, ct, GMAXC);
    int defh = gs->height.u == U_PX ? (int)rl(gs->height, 0) - (gs->border_box ? vt(b) : 0) : -1;
    int nr = grid_expand(&gs->grows, defh, rgap, rt, GMAXR);
    for (int i = nc; i < gs->gar_c && i < GMAXC; i++) ct[i] = gs->gauto_col;
    nc = MAX(nc, MIN(gs->gar_c, GMAXC));
    for (int i = nr; i < gs->gar_r && i < GMAXR; i++) rt[i] = gs->gauto_row;
    nr = MAX(nr, MIN(gs->gar_r, GMAXR));
    int enc = nc, enr = nr;

    /* posicionamento: primeiro os de linha e coluna definidas, depois os automáticos */
    int k = 0;
    for (box_t *c = b->first; c; c = c->next) {
        if (c->abspos) continue;
        gitem_t *g = &it[k++];
        g->b = c;
        g->r0 = g->c0 = -1;
        if (c->kind == B_LINES) continue;
        style_t *s = c->st;
        int a, z;
        if (grid_resolve(&s->gcol, gs->gareas, gs->gar_r, gs->gar_c, true, enc, &a, &z)) { g->c0 = MIN(a, GMAXC - 1); g->c1 = MIN(MAX(z, g->c0 + 1), GMAXC); }
        if (grid_resolve(&s->grw, gs->gareas, gs->gar_r, gs->gar_c, false, enr, &a, &z)) { g->r0 = MIN(a, GMAXR - 1); g->r1 = MIN(MAX(z, g->r0 + 1), GMAXR); }
    }
    for (int i = 0; i < ni; i++) if (it[i].c0 >= 0) nc = MAX(nc, it[i].c1);
    if (nc < 1) nc = 1;
    for (int i = 0; i < ni; i++) {
        gitem_t *g = &it[i];
        if (g->c0 >= 0 && g->r0 >= 0) for (int r = g->r0; r < g->r1; r++) for (int q = g->c0; q < g->c1; q++) occ[r * GMAXC + q] = 1;
    }
    int cur_r = 0, cur_c = 0;
    for (int i = 0; i < ni; i++) {
        gitem_t *g = &it[i];
        if (g->c0 >= 0 && g->r0 >= 0) continue;
        style_t *s = g->b->kind == B_LINES ? NULL : g->b->st;
        int cs = s && s->gcol.span > 0 && g->c0 < 0 ? s->gcol.span : 1, rs = s && s->grw.span > 0 && g->r0 < 0 ? s->grw.span : 1;
        if (g->c0 >= 0) cs = g->c1 - g->c0;
        if (cs > nc) cs = nc;
        if (g->r0 >= 0) {
            /* linha definida: primeira coluna livre nela */
            int q = 0;
            for (; q + cs <= nc; q++) { bool ok = true; for (int r = g->r0; r < g->r1 && ok; r++) for (int x = q; x < q + cs; x++) if (occ[r * GMAXC + x]) ok = false; if (ok) break; }
            if (q + cs > nc) q = 0;
            g->c0 = q; g->c1 = q + cs;
        } else {
            int fixc = g->c0;
            for (int guard = 0; guard < GMAXR * 2; guard++) {
                int q = fixc >= 0 ? fixc : cur_c;
                if (fixc < 0 && q + cs > nc) { cur_r++; cur_c = 0; continue; }
                if (fixc >= 0 && guard && q == fixc) {}
                bool ok = cur_r + rs <= GMAXR;
                for (int r = cur_r; r < cur_r + rs && ok; r++) for (int x = q; x < q + cs; x++) if (occ[r * GMAXC + x]) { ok = false; break; }
                if (ok) { g->c0 = q; g->c1 = q + cs; g->r0 = cur_r; g->r1 = cur_r + rs; if (fixc < 0) cur_c = q + cs; break; }
                if (fixc >= 0) cur_r++;
                else { cur_c++; if (cur_c + cs > nc) { cur_r++; cur_c = 0; } }
            }
            if (g->r0 < 0) { g->r0 = MIN(cur_r, GMAXR - 1); g->r1 = g->r0 + 1; if (g->c0 < 0) { g->c0 = 0; g->c1 = cs; } }
        }
        for (int r = g->r0; r < g->r1; r++) for (int q = g->c0; q < g->c1; q++) occ[r * GMAXC + q] = 1;
    }
    for (int i = 0; i < ni; i++) nr = MAX(nr, it[i].r1);
    for (int i = enc; i < nc; i++) ct[i] = gs->gauto_col;
    for (int i = enr; i < nr; i++) rt[i] = gs->gauto_row;
    /* auto-fit: trilhas repetidas vazias somem */
    if (gs->gcols.rep_mode == 2) {
        for (int q = 0; q < nc; q++) {
            bool used = false;
            for (int i = 0; i < ni && !used; i++) used = q >= it[i].c0 && q < it[i].c1;
            if (!used && q >= gs->gcols.rep_at) ct[q] = (gtrack_t){{0, U_PX}, {0, U_PX}};
        }
    }

    /* larguras das colunas */
    for (int i = 0; i < ni; i++) {
        gitem_t *g = &it[i];
        box_t *c = g->b;
        if (c->kind != B_LINES) { metrics(c, cw); g->ml = (int)c->m[3]; g->mr = (int)c->m[1]; g->mt = (int)c->m[0]; g->mb = (int)c->m[2]; }
        minmax(L, c);
    }
    float limit[GMAXC];
    bool isfr[GMAXC];
    float frsum = 0;
    int ngaps = nc > 1 ? nc - 1 : 0;
    for (int q = 0; q < nc; q++) {
        gtrack_t t = ct[q];
        int mn = g_def(t.mn, cw), mx = g_def(t.mx, cw);
        cwid[q] = mn > 0 ? mn : 0;
        isfr[q] = t.mx.u == U_FR;
        if (isfr[q]) frsum += t.mx.v;
        limit[q] = mx >= 0 ? mx : isfr[q] ? 0 : -1;   /* -1: limite do conteúdo */
        bool cmin = t.mn.u == U_AUTO || t.mn.u == U_MINC || t.mn.u == U_MAXC;
        bool cmax = t.mx.u == U_AUTO || t.mx.u == U_MAXC || t.mx.u == U_MINC;
        int need_min = 0, need_max = 0;
        for (int i = 0; i < ni; i++) {
            gitem_t *g = &it[i];
            if (g->c0 != q || g->c1 != q + 1) continue;
            box_t *c = g->b;
            int m = g->ml + g->mr;
            int imin = c->minw + m, imax = c->maxw + m;
            if (c->kind != B_LINES && c->st->clip_overflow && t.mn.u == U_AUTO) imin = m;
            need_min = MAX(need_min, t.mn.u == U_MAXC ? imax : imin);
            need_max = MAX(need_max, t.mx.u == U_MINC ? imin : imax);
        }
        if (cmin) cwid[q] = MAX(cwid[q], need_min);
        if (cmax && !isfr[q]) limit[q] = need_max;
        if (limit[q] >= 0 && limit[q] < cwid[q] && !isfr[q]) limit[q] = cwid[q];
    }
    int used = (int)(ngaps * cgap);
    for (int q = 0; q < nc; q++) used += cwid[q];
    int free_ = cw - used;
    /* cresce as não-fr até o limite, por igual */
    for (int pass = 0; pass < 8 && free_ > 0; pass++) {
        int cand = 0;
        for (int q = 0; q < nc; q++) if (!isfr[q] && limit[q] > cwid[q]) cand++;
        if (!cand) break;
        int share = MAX(1, free_ / cand);
        for (int q = 0; q < nc && free_ > 0; q++) if (!isfr[q] && limit[q] > cwid[q]) {
            int add = MIN(share, (int)limit[q] - cwid[q]);
            if (add > free_) add = free_;
            cwid[q] += add;
            free_ -= add;
        }
    }
    if (frsum > 0) {
        /* fr: o que sobra, proporcional, sem ficar abaixo do mínimo de cada trilha */
        bool fixedfr[GMAXC] = {0};
        for (int pass = 0; pass < 4; pass++) {
            int rest = cw - (int)(ngaps * cgap);
            float fs = 0;
            for (int q = 0; q < nc; q++) { if (!isfr[q] || fixedfr[q]) rest -= cwid[q]; else fs += ct[q].mx.v; }
            if (fs <= 0) break;
            float unit = rest > 0 ? rest / (fs < 1 ? 1 : fs) : 0;
            bool again = false;
            for (int q = 0; q < nc; q++) if (isfr[q] && !fixedfr[q]) {
                int want = (int)(unit * ct[q].mx.v);
                int mn = g_def(ct[q].mn, cw);
                int floor_ = ct[q].mn.u == U_AUTO ? cwid[q] : mn > 0 ? mn : 0;
                if (want < floor_) { cwid[q] = floor_; fixedfr[q] = true; again = true; }
            }
            if (!again) { for (int q = 0; q < nc; q++) if (isfr[q] && !fixedfr[q]) cwid[q] = (int)(unit * ct[q].mx.v); break; }
        }
    } else if (free_ > 0 && gs->justify == FJ_START) {
        /* justify-content normal: as trilhas auto esticam para ocupar o espaço */
        int na = 0;
        for (int q = 0; q < nc; q++) if (ct[q].mx.u == U_AUTO) na++;
        if (na) for (int q = 0; q < nc; q++) if (ct[q].mx.u == U_AUTO) { int add = free_ / na; cwid[q] += add; }
    }
    int colx[GMAXC + 1];
    int total = 0;
    for (int q = 0; q < nc; q++) total += cwid[q];
    total += (int)(ngaps * cgap);
    int jx = 0, jgap = 0;
    if (total < cw) {
        int sp = cw - total;
        if (gs->justify == FJ_CENTER) jx = sp / 2;
        else if (gs->justify == FJ_END) jx = sp;
        else if (gs->justify == FJ_BETWEEN && nc > 1) jgap = sp / (nc - 1);
        else if (gs->justify == FJ_AROUND) { jgap = sp / nc; jx = jgap / 2; }
        else if (gs->justify == FJ_EVENLY) { jgap = sp / (nc + 1); jx = jgap; }
    }
    colx[0] = cx + jx;
    for (int q = 0; q < nc; q++) colx[q + 1] = colx[q] + cwid[q] + (int)cgap + jgap;

    /* layout de cada item na largura da área; alturas das linhas */
    for (int i = 0; i < ni; i++) {
        gitem_t *g = &it[i];
        box_t *c = g->b;
        int aw = colx[g->c1] - colx[g->c0] - (int)cgap - jgap;
        if (c->kind == B_LINES) { layout_lines(L, c, colx[g->c0], 0, aw, gs); g->h = c->h; continue; }
        int js = c->st->justify_self ? c->st->justify_self : gs->justify_items;
        /* margens auto no eixo inline absorvem o espaço livre da área (CSS Grid 11.2) e desligam o stretch */
        bool aml = c->st->margin[3].u == U_AUTO, amr = c->st->margin[1].u == U_AUTO;
        bool stretch_w = c->st->width.u == U_AUTO && c->kind != B_REPLACED && (js == FA_AUTO || js == FA_STRETCH) && !aml && !amr;
        int w = stretch_w ? MAX(0, aw - g->ml - g->mr) : used_width(L, c, MAX(0, aw - g->ml - g->mr), true);
        int x = colx[g->c0] + g->ml;
        if (!stretch_w) {
            int sp = aw - g->ml - g->mr - w;
            if (aml || amr) { if (sp > 0) x += aml && amr ? sp / 2 : aml ? sp : 0; }
            else if (js == FA_CENTER) x += sp / 2;
            else if (js == FA_END) x += sp;
        }
        layout_block(L, c, x, g->mt, w);
        g->h = c->h + g->mt + g->mb;
    }
    for (int r = 0; r < nr; r++) {
        int mn = g_def(rt[r].mn, defh), mx = g_def(rt[r].mx, defh);
        rhei[r] = mn > 0 ? mn : 0;
        if (mx >= 0 && rt[r].mn.u != U_AUTO && rt[r].mx.u != U_FR) { rhei[r] = MAX(rhei[r], mx); continue; }
        if (mx >= 0 && mn >= 0) { rhei[r] = mx; continue; }
        int need = 0;
        for (int i = 0; i < ni; i++) if (it[i].r0 == r && it[i].r1 == r + 1) need = MAX(need, it[i].h);
        rhei[r] = MAX(rhei[r], need);
        if (mx >= 0 && rhei[r] > mx && rt[r].mx.u != U_FR) rhei[r] = MAX(mx, mn > 0 ? mn : 0);
    }
    /* itens que cruzam linhas: o que faltar vai para a última linha automática da faixa */
    for (int i = 0; i < ni; i++) {
        gitem_t *g = &it[i];
        if (g->r1 - g->r0 < 2) continue;
        int sum = (int)((g->r1 - g->r0 - 1) * rgap);
        for (int r = g->r0; r < g->r1; r++) sum += rhei[r];
        if (sum >= g->h) continue;
        int tgt = g->r1 - 1;
        for (int r = g->r1 - 1; r >= g->r0; r--) if (rt[r].mx.u == U_AUTO || rt[r].mx.u == U_FR) { tgt = r; break; }
        rhei[tgt] += g->h - sum;
    }
    /* linhas fr com altura definida do container */
    if (defh >= 0) {
        float fs = 0;
        int rest = defh - (int)((nr > 1 ? nr - 1 : 0) * rgap);
        for (int r = 0; r < nr; r++) { if (rt[r].mx.u == U_FR) fs += rt[r].mx.v; else rest -= rhei[r]; }
        if (fs > 0 && rest > 0) for (int r = 0; r < nr; r++) if (rt[r].mx.u == U_FR) rhei[r] = MAX(rhei[r], (int)(rest * rt[r].mx.v / (fs < 1 ? 1 : fs)));
    }
    int rowy[GMAXR + 1];
    rowy[0] = cy;
    for (int r = 0; r < nr; r++) rowy[r + 1] = rowy[r] + rhei[r] + (int)rgap;
    int h = nr ? rowy[nr] - cy - (int)rgap : 0;
    int ob = cy + h;
    for (int i = 0; i < ni; i++) {
        gitem_t *g = &it[i];
        box_t *c = g->b;
        int ah = rowy[g->r1] - rowy[g->r0] - (int)rgap;
        int ty = rowy[g->r0];
        if (c->kind != B_LINES) {
            int as = c->st->align_self ? c->st->align_self : gs->align_items;
            int ih = c->h;
            if ((as == FA_AUTO || as == FA_STRETCH) && c->st->height.u == U_AUTO && c->kind != B_REPLACED) {
                int want = ah - g->mt - g->mb;
                if (want > c->h) { c->h = want; c->ob = MAX(c->ob, c->y + c->h); }
            } else if (as == FA_CENTER) ty += (ah - ih - g->mt - g->mb) / 2;
            else if (as == FA_END) ty += ah - ih - g->mt - g->mb;
            translate(c, 0, ty + g->mt - c->y);
        } else translate(c, 0, ty - c->y);
        ob = MAX(ob, c->ob);
    }
    kfree(it); kfree(ct); kfree(rt); kfree(occ); kfree(cwid); kfree(rhei);
    *obp = ob;
    return h;
}

/* ------------------------------------------------------------ position: absolute e fixed (CSS 2.1, 10.3.7 e 10.6.4) */
static void layout_abs(lay_t *L, box_t *c, int cbx, int cby, int cbw, int cbh) {
    style_t *st = c->st;
    metrics(c, cbw);
    box_t *p = c->parent;
    int sx = p ? p->x + c->sx : cbx, sy = p ? p->y + c->sy : cby;
    len_t *in = st->inset;
    bool ht = in[0].u != U_AUTO, hr = in[1].u != U_AUTO, hb = in[2].u != U_AUTO, hl = in[3].u != U_AUTO;
    int t = ht ? rl(in[0], cbh) : 0, r = hr ? rl(in[1], cbw) : 0, bo = hb ? rl(in[2], cbh) : 0, l = hl ? rl(in[3], cbw) : 0;
    int mh = (int)(c->m[1] + c->m[3]);
    int w;
    if (c->kind == B_REPLACED || st->width.u != U_AUTO) w = used_width(L, c, cbw, true);
    else if (hl && hr) {
        w = cbw - l - r - mh;
        if (st->max_w.u == U_PX || st->max_w.u == U_PCT) { int mx = rl(st->max_w, cbw) + (st->border_box ? 0 : hz(c)); if (w > mx) w = mx; }
        if (w < hz(c)) w = hz(c);
    } else {
        int avail = cbw - (hl ? l : 0) - (hr ? r : 0);
        w = used_width(L, c, avail < 0 ? 0 : avail, true);
    }
    int x = hl && !(hr && st->rtl && st->width.u != U_AUTO) ? cbx + l + (int)c->m[3] : hr ? cbx + cbw - r - (int)c->m[1] - w : sx + (int)c->m[3];
    if (!hl && !hr && p && p->st && p->st->rtl) {
        /* posição estática em rtl: a borda direita na borda direita do conteúdo do bloco que a contém */
        int pr = p->x + p->w - (int)(p->b[1] + p->p[1]);
        if (p->kind == B_LINES && p->parent) pr = p->parent->x + p->parent->w - (int)(p->parent->b[1] + p->parent->p[1]);
        x = pr - (int)c->m[1] - w;
    }
    int y = ht ? cby + t + (int)c->m[0] : sy + (int)c->m[0];
    layout_block(L, c, x, y, w);
    if (ht && hb && st->height.u == U_AUTO && c->kind != B_REPLACED) {
        int hh = cbh - t - bo - (int)c->m[0] - (int)c->m[2];
        if (hh > c->h) { c->h = hh; c->ob = MAX(c->ob, c->y + c->h); }
    } else if (!ht && hb) {
        int ny = cby + cbh - bo - (int)c->m[2] - c->h;
        translate(c, 0, ny - c->y);
    }
}

/* posiciona as caixas guardadas desde mark no bloco de contenção (x, y, w, h = caixa de padding).
 * stop: até onde o transbordo sobe na árvore; fixed só sai na raiz (root) */
static void abs_flush(lay_t *L, int mark, int cbx, int cby, int cbw, int cbh, box_t *stop, bool root) {
    int keep = mark;
    for (int i = mark; i < L->nabs; i++) {
        box_t *c = L->abs[i];
        if (c->abspos == 2 && !root) { L->abs[keep++] = c; continue; }
        layout_abs(L, c, cbx, cby, cbw, cbh);
        for (box_t *q = c->parent; q && q != stop; q = q->parent) q->ob = MAX(q->ob, c->ob);
        if (root && c->abspos == 2 && L->d->nfixed < 256) {
            if (!L->d->fixed) L->d->fixed = arena_alloc(L->a, sizeof(box_t *) * 256);
            if (L->d->fixed) L->d->fixed[L->d->nfixed++] = c;
        }
    }
    L->nabs = keep;
}

static void layout_block(lay_t *L, box_t *b, int x, int y, int w) {
    style_t *st = b->st;
    int abs_mark = L->nabs;
    bool bfc = b->kind != B_LINES && is_bfc(b);
    int fl_save = L->nfl, flo_save = L->flo;
    if (bfc) L->flo = L->nfl;
    b->x = x;
    b->y = y;
    b->w = w;
    if (b->node) b->node->ay = y;
    int cx = x + (int)(b->b[3] + b->p[3]), cy = y + (int)(b->b[0] + b->p[0]);
    int cw = w - hz(b);
    if (cw < 0) cw = 0;
    int h = 0, ob = y;
    if (b->kind == B_TABLE) { h = layout_table(L, b, cx, cy, cw); ob = cy + h; }
    else if (b->kind == B_REPLACED) { h = b->ih; ob = cy + h; }
    else if (st->flex && b->kind == B_BLOCK) h = layout_flex(L, b, cx, cy, cw, &ob);
    else if (st->grid && b->kind == B_BLOCK) h = layout_grid(L, b, cx, cy, cw, &ob);
    else h = layout_children(L, b, cx, cy, cw, &ob);
    if (bfc) {
        /* a raiz de um contexto de formatação contém os floats dela (CSS 2.1, 10.6.7) */
        int fb = fl_bottom(L, 3);
        if (fb != FL_NONE && fb - cy > h) h = fb - cy;
        L->nfl = fl_save;
        L->flo = flo_save;
    }
    if (st->height.u == U_PCT && b->kind != B_REPLACED && !b->abspos) {
        /* porcentagem: só contra um bloco de contenção de altura definida (CSS 2.1, 10.5); senão, auto */
        int base = cb_def_h(L, b->parent, 0);
        if (base >= 0) {
            int eh = rl(st->height, base);
            if (st->border_box) eh -= vt(b);
            h = MAX(0, eh);
        }
    }
    if (st->max_h.u == U_PCT) { int base = cb_def_h(L, b->parent, 0); if (base >= 0) { int mh = rl(st->max_h, base) - (st->border_box ? vt(b) : 0); if (h > MAX(0, mh)) h = MAX(0, mh); } }
    if (st->min_h.u == U_PCT) { int base = cb_def_h(L, b->parent, 0); if (base >= 0) { int mh = rl(st->min_h, base) - (st->border_box ? vt(b) : 0); if (mh > h) h = mh; } }
    if (st->height.u == U_PX && b->kind != B_REPLACED) {
        int eh = rl(st->height, 0);
        if (st->border_box) eh -= vt(b);
        /* altura declarada é exata: o que não couber transborda (ob continua cobrindo o conteúdo) */
        h = MAX(0, eh);
    }
    /* max-height e depois min-height (min vence); valores da caixa de borda em border-box */
    if (st->max_h.u == U_PX) { int mh = rl(st->max_h, 0) - (st->border_box ? vt(b) : 0); if (h > MAX(0, mh)) h = MAX(0, mh); }
    if (st->min_h.u == U_PX) { int mh = rl(st->min_h, 0) - (st->border_box ? vt(b) : 0); if (mh > h) h = mh; }
    b->h = h + vt(b);
    b->ob = MAX(ob, b->y + b->h);
    if (st->position && b->kind != B_LINES && L->nabs > abs_mark)
        abs_flush(L, abs_mark, b->x + (int)b->b[3], b->y + (int)b->b[0], b->w - (int)(b->b[1] + b->b[3]),
                  b->h - (int)(b->b[0] + b->b[2]), b->parent, false);
    if (st->position == 1 && !b->abspos) {
        /* relative: desloca a caixa pronta, sem mexer no fluxo dos irmãos */
        len_t *in = st->inset;
        int dx = in[3].u != U_AUTO ? rl(in[3], w) : in[1].u != U_AUTO ? -rl(in[1], w) : 0;
        int dy = in[0].u != U_AUTO && in[0].u != U_PCT ? rl(in[0], 0) : in[2].u != U_AUTO && in[2].u != U_PCT ? -rl(in[2], 0) : 0;
        if (dx || dy) translate(b, dx, dy);
    }
}

static int layout_table(lay_t *L, box_t *t, int x, int y, int cw) {
    int cy = y;
    int ob = y;
    /* legendas */
    for (box_t *c = t->first; c; c = c->next) {
        if (c->kind != B_BLOCK) continue;
        metrics(c, cw);
        layout_block(L, c, x, cy, cw);
        cy += c->h;
    }
    gcell_t *g;
    int nr, nc;
    int n = build_grid(L, t, &g, &nr, &nc);
    if (!nc || !n) { kfree(g); return cy - y; }
    int cmin[256], cmax[256], cfix[256], colw[256], colx[257];
    float cpct[256];
    table_columns(L, t, g, n, nc, cmin, cmax, cfix, cpct);
    int sp = (int)table_spacing(t);
    int avail = cw - sp * (nc + 1);
    if (avail < 0) avail = 0;
    for (int c = 0; c < nc; c++) if (cpct[c] > 0) { int tw = (int)(cpct[c] * avail / 100.0f); cmax[c] = MAX(tw, cmin[c]); }
    int smin = 0, smax = 0;
    for (int c = 0; c < nc; c++) { smin += cmin[c]; smax += cmax[c]; }
    if (smax <= avail) {
        int extra = avail - smax;
        /* distribui sobra preferindo colunas sem largura fixa */
        int flex = 0;
        for (int c = 0; c < nc; c++) if (cfix[c] < 0 && cpct[c] <= 0) flex += cmax[c] > 0 ? cmax[c] : 1;
        int nflex = 0;
        for (int c = 0; c < nc; c++) if (cfix[c] < 0 && cpct[c] <= 0) nflex++;
        for (int c = 0; c < nc; c++) {
            colw[c] = cmax[c];
            if (extra > 0 && nflex) {
                if (cfix[c] < 0 && cpct[c] <= 0) colw[c] += (int)((i64)extra * (cmax[c] > 0 ? cmax[c] : 1) / MAX(flex, 1));
            } else if (extra > 0 && smax > 0) colw[c] += (int)((i64)extra * cmax[c] / smax);
            else if (extra > 0) colw[c] += extra / nc;
        }
    } else if (smin >= avail) {
        for (int c = 0; c < nc; c++) colw[c] = cmin[c];
    } else {
        int range = smax - smin;
        for (int c = 0; c < nc; c++) colw[c] = cmin[c] + (int)((i64)(cmax[c] - cmin[c]) * (avail - smin) / MAX(range, 1));
    }
    colx[0] = x + sp;
    for (int c = 0; c < nc; c++) colx[c + 1] = colx[c] + colw[c] + sp;
    /* linhas */
    int *rowh = kcalloc((usize)nr + 1, sizeof(int));
    int *rowy = kcalloc((usize)nr + 1, sizeof(int));
    if (!rowh || !rowy) { kfree(rowh); kfree(rowy); kfree(g); return cy - y; }
    int spv = (int)table_spacing_v(t);
    int ry = cy + spv;
    int gi = 0;
    box_t *rbox = t->first;
    for (int r = 0; r < nr; r++) {
        while (rbox && rbox->kind != B_ROW) rbox = rbox->next;
        rowy[r] = ry;
        int rh = 0;
        if (rbox && rbox->st && rbox->st->height.u == U_PX) rh = rl(rbox->st->height, 0);
        int g0 = gi;
        while (gi < n && g[gi].row == r) {
            box_t *c = g[gi].cell;
            int col = g[gi].col, cs = MIN(c->colspan, nc - col);
            int w = colx[col + cs] - colx[col] - sp;
            metrics(c, w);
            c->has_minmax = c->has_minmax;
            layout_block(L, c, colx[col], ry, w);
            if (c->rowspan == 1) rh = MAX(rh, c->h);
            gi++;
        }
        rowh[r] = rh;
        if (rbox) { rbox->x = x + sp; rbox->y = ry; rbox->w = cw - 2 * sp; rbox->h = rh; rbox->ob = ry + rh; }
        (void)g0;
        ry += rh + spv;
        if (rbox) rbox = rbox->next;
    }
    /* altura final das células e alinhamento vertical */
    for (int i = 0; i < n; i++) {
        box_t *c = g[i].cell;
        int r = g[i].row, rs = MIN(c->rowspan, nr - r);
        int h = 0;
        for (int k = 0; k < rs; k++) h += rowh[r + k] + (k ? spv : 0);
        int content = c->h;
        if (h < content) h = content;
        int dy = 0;
        int va = c->st->valign;
        if (va == VA_MIDDLE || va == VA_BASELINE) dy = (h - content) / 2;
        else if (va == VA_BOTTOM) dy = h - content;
        if (dy > 0) for (box_t *ch = c->first; ch; ch = ch->next) translate(ch, 0, dy);
        c->h = h;
        c->ob = MAX(c->ob + dy, c->y + h);
        ob = MAX(ob, c->ob);
    }
    int total = ry - y;
    kfree(rowh);
    kfree(rowy);
    kfree(g);
    (void)ob;
    return total;
}

/* ============================================================ API */
static void gather_css(doc_t *d, sbuf_t *css, node_t *n) {
    for (node_t *c = n->first; c; c = c->next) {
        if (c->type != N_ELEM) continue;
        int ol;
        const char *ov = (c->tag == T_LINK || c->tag == T_STYLE) ? web_cssom_text(c, &ol) : NULL;
        if (c->tag == T_LINK && (c->text || ov)) {
            /* folha externa já baixada pelo navegador (texto guardado no próprio nó), ou o que o CSSOM escreveu nela */
            const char *media = node_attr(c, "media");
            if (!(media && strstr(media, "print") && !strstr(media, "screen") && !strstr(media, "all"))) {
                if (ov) sb_putn(css, ov, ol); else sb_putn(css, c->text, c->len);
                sb_putc(css, '\n');
            }
        } else if (c->tag == T_STYLE) {
            const char *media = node_attr(c, "media");
            if (media && (strstr(media, "print") && !strstr(media, "screen"))) continue;
            if (ov) { sb_putn(css, ov, ol); sb_putc(css, '\n'); continue; }
            for (node_t *t = c->first; t; t = t->next) if (t->type == N_TEXT) { sb_putn(css, t->text, t->len); sb_putc(css, '\n'); }
        } else if (c->tag != T_SVG && c->tag != T_SCRIPT) gather_css(d, css, c);
    }
}

void doc_layout(doc_t *d, int width, int vh, float zoom) {
    if (d) d->vh = vh;   /* antes do layout: a altura da janela é a do bloco de contenção inicial (height em %) */
    if (!d) return;
    u64 t0 = timer_ticks();
    if (zoom != d->styled_zoom) d->need_style = true;
    if (d->need_style) {
        int vw = (int)(width / zoom);
        if (!d->sheet) {
            sbuf_t css = {0};
            gather_css(d, &css, d->root);
            int al;
            const char *ad = web_cssom_adopted(d->root, &al);   /* CSSOM 6.1: as adotadas vêm depois das do documento */
            if (ad) { sb_putn(&css, ad, al); sb_putc(&css, '\n'); }
            web_cssom_registered(d, &css);
            d->sheet = css_parse(css.p ? css.p : "", css.len, vw, NULL);
            sb_free(&css);
        }
        css_style_tree(d->root, css_ua_sheet(), d->sheet, &d->arena, zoom, width, vh);
        d->styled_zoom = zoom;
        d->zoom = zoom;
        d->need_style = false;
        /* cor de fundo da tela: html, senão body */
        u32 bg = 0;
        if (d->html && d->html->st && C_A(d->html->st->bg)) bg = d->html->st->bg;   /* documento XML: pode não ter body */
        else if (d->body && d->body->st && C_A(d->body->st->bg)) bg = d->body->st->bg;
        d->canvas_bg = C_A(bg) ? (bg | 0xFF000000u) : d->transparent ? 0 : RGB(255, 255, 255);
    }
    arena_free(&d->larena);
    d->rootbox = NULL;
    lay_t L = {0};
    L.d = d;
    L.a = &d->larena;
    if (d->html && d->html->st && d->html->st->display != D_NONE) {
        d->rootbox = gen_block(&L, d->html);
        if (d->rootbox) {
            metrics(d->rootbox, width);
            int w = used_width(&L, d->rootbox, width, false);
            d->fixed = NULL;
            d->nfixed = 0;
            layout_block(&L, d->rootbox, (int)d->rootbox->m[3], (int)d->rootbox->m[0], w);
            /* sem ancestral posicionado: bloco de contenção inicial (a janela) */
            abs_flush(&L, 0, 0, 0, width, vh > 0 ? vh : 600, NULL, true);
        }
    }
    kfree(L.abs);
    kfree(L.fl);
    kfree(L.it);
    kfree(L.fr);
    kfree(L.ln);
    d->layout_w = width;
    d->height = d->rootbox ? MAX(d->rootbox->ob, d->rootbox->y + d->rootbox->h + (int)d->rootbox->m[2]) : 0;
    d->need_layout = false;
    d->last_layout = timer_ticks();
    u64 dt = d->last_layout - t0;
    d->layout_ms = (u32)dt;
    if (dt > 50) kprintf("Horizonte: layout em %llu ms (%d nós)\n", dt, d->node_count);
}

/* ============================================================ pintura */
typedef struct {
    ui_t *u;
    surface_t *s;
    doc_t *d;
    int ox, oy;       /* deslocamento documento → superfície */
    int top, bot;     /* faixa visível em coordenadas do documento */
    node_t *hover;
} pctx_t;

static int first_baseline(box_t *b) {
    for (box_t *c = b->first; c; c = c->next) {
        if (c->kind == B_LINES && c->nfrags) {
            for (int i = 0; i < c->nfrags; i++) if (c->frags[i].t) return c->frags[i].base;
            return c->frags[0].base;
        }
        if (c->kind == B_BLOCK) { int r = first_baseline(c); if (r) return r; }
    }
    return 0;
}

static void paint_box(pctx_t *P, box_t *b);

/* ------------------------------------------------------------ camadas de imagem */
/* tamanho intrínseco; 0 se não houver */
static void layer_intrinsic(img_t *im, int *iw, int *ih) {
    *iw = *ih = 0;
    if (im->svg) { float w, h; if (svg_intrinsic(im->svg, im->svglen, &w, &h)) { *iw = (int)(w + 0.5f); *ih = (int)(h + 0.5f); } }
    else if (im->surf) { *iw = im->surf->w; *ih = im->surf->h; }
}

/* tamanho do ladrilho de uma camada numa área w x h (background-size, CSS Backgrounds 3, 3.9) */
static void layer_tile(const struct bglayer *ly, img_t *im, int w, int h, int *tw, int *th) {
    int iw, ih;
    layer_intrinsic(im, &iw, &ih);
    if (iw <= 0 || ih <= 0) { iw = w; ih = h; }
    if (ly->sz == 1 || ly->sz == 2) {
        float sx = (float)w / iw, sy = (float)h / ih;
        float s = ly->sz == 1 ? MAX(sx, sy) : MIN(sx, sy);
        *tw = (int)(iw * s + 0.5f);
        *th = (int)(ih * s + 0.5f);
    } else if (ly->sz == 3) {
        bool aw = ly->szv[0].u == U_AUTO, ah = ly->szv[1].u == U_AUTO;
        int vw = aw ? 0 : rl(ly->szv[0], w), vh = ah ? 0 : rl(ly->szv[1], h);
        if (!aw && !ah) { *tw = vw; *th = vh; }
        else if (!aw) { *tw = vw; *th = iw ? vw * ih / iw : vw; }
        else { *th = vh; *tw = ih ? vh * iw / ih : vh; }
    } else { *tw = iw; *th = ih; }
    if (*tw < 1) *tw = 1;
    if (*th < 1) *th = 1;
}

/* superfície da imagem no tamanho do ladrilho (SVG redesenhado, bitmap reamostrado), guardada em im->scaled */
static surface_t *layer_surface(img_t *im, int tw, int th) {
    if (tw > 4096 || th > 4096) return NULL;
    if (im->scaled && im->scaled->w == tw && im->scaled->h == th) return im->scaled;
    surface_t *s = NULL;
    if (im->svg) s = svg_render_ex(im->svg, im->svglen, tw, th, 0xFF000000u);
    else if (im->surf) s = im->surf->w == tw && im->surf->h == th ? NULL : image_scale(im->surf, tw, th);
    if (!s && im->surf && im->surf->w == tw && im->surf->h == th) return im->surf;
    if (!s) return NULL;
    surface_free(im->scaled);
    im->scaled = s;
    return s;
}

/* posições dos ladrilhos de uma camada na área (x, y, w, h); chama fn para cada um dentro do recorte */
static void layer_paint(pctx_t *P, const struct bglayer *ly, img_t *im, int x, int y, int w, int h, u32 mask_color) {
    if (!im || im->state != IMG_OK || w <= 0 || h <= 0) return;
    int tw, th;
    layer_tile(ly, im, w, h, &tw, &th);
    surface_t *s = layer_surface(im, tw, th);
    if (!s) return;
    int px = ly->pos[0].u == U_PCT ? (int)((w - tw) * ly->pos[0].v / 100.0f) : rl(ly->pos[0], w);
    int py = ly->pos[1].u == U_PCT ? (int)((h - th) * ly->pos[1].v / 100.0f) : rl(ly->pos[1], h);
    bool rx = ly->rep == 0 || ly->rep == 2, ry = ly->rep == 0 || ly->rep == 3;
    int x0 = x + px, y0 = y + py;
    if (rx) { while (x0 > x) x0 -= tw; }
    if (ry) { while (y0 > y) y0 -= th; }
    rect_t pc = surface_push_clip(P->s, (rect_t){x, y, w, h});
    u8 *alpha = NULL;
    if (mask_color) {
        alpha = kmalloc((usize)tw * (usize)th);
        if (!alpha) { surface_pop_clip(P->s, pc); return; }
        for (int j = 0; j < th; j++) for (int i = 0; i < tw; i++) alpha[j * tw + i] = (u8)(s->px[j * s->stride + i] >> 24);
    }
    int n = 0;
    for (int ty = y0; ty < y + h && n < 2000; ty += th) {
        for (int tx = x0; tx < x + w && n < 2000; tx += tw, n++) {
            if (alpha) gfx_mask(P->s, tx, ty, alpha, tw, th, tw, mask_color);
            else gfx_blit_scaled(P->s, s, tx, ty, tw, th, 255);
            if (!rx) break;
        }
        if (!ry) break;
    }
    kfree(alpha);
    surface_pop_clip(P->s, pc);
}

/* box-shadow externa: fica só fora da caixa de borda */
static void paint_shadow(pctx_t *P, style_t *st, int x, int y, int w, int h, float r) {
    u32 c = st->sh_color;
    if (!C_A(c)) return;
    int sp = st->sh_spread;
    int sx = x + st->sh_dx - sp, sy = y + st->sh_dy - sp, sw = w + 2 * sp, sh = h + 2 * sp;
    if (sw <= 0 || sh <= 0) return;
    if (st->sh_blur <= 0) {
        /* sem desfoque: a faixa da sombra que sobra fora da caixa, em até 4 retângulos */
        int ax0 = sx, ay0 = sy, ax1 = sx + sw, ay1 = sy + sh;
        int bx0 = x, by0 = y, bx1 = x + w, by1 = y + h;
        if (ay0 < by0) gfx_fill(P->s, ax0, ay0, ax1 - ax0, MIN(by0, ay1) - ay0, c);
        if (ay1 > by1) gfx_fill(P->s, ax0, MAX(by1, ay0), ax1 - ax0, ay1 - MAX(by1, ay0), c);
        int my0 = MAX(ay0, by0), my1 = MIN(ay1, by1);
        if (my1 > my0) {
            if (ax0 < bx0) gfx_fill(P->s, ax0, my0, MIN(bx0, ax1) - ax0, my1 - my0, c);
            if (ax1 > bx1) gfx_fill(P->s, MAX(bx1, ax0), my0, ax1 - MAX(bx1, ax0), my1 - my0, c);
        }
        return;
    }
    /* com desfoque: a máscara de sombra do gfx (preta), com o alfa da cor pesado pelo quanto ela é escura */
    int lum = (int)((((c >> 16) & 255) * 3 + ((c >> 8) & 255) * 6 + (c & 255)) / 10);
    int a = (int)C_A(c) * (255 - lum) / 255;
    if (a <= 0) return;
    gfx_shadow(P->s, sx, sy, sw, sh, r + MAX(0, sp), st->sh_blur, a, 0);
}

/* ---------------------------------------------------------------- backdrop-filter (Filter Effects 2) */
/* desfoque de caixa em uma dimensão (n pixels com passo st), janela de 2r+1, bordas repetidas: três passadas de
   caixa aproximam a gaussiana de desvio σ (o tamanho de cada caixa sai de σ, como em "Fast Almost-Gaussian
   Filtering", W. Jarosz) */
static void box_blur_line(u32 *px, int n, int st, int r, u32 *tmp) {
    if (r <= 0 || n <= 1) return;
    for (int i = 0; i < n; i++) tmp[i] = px[(usize)i * st];
    u32 sa = 0, sr = 0, sg = 0, sb = 0, w = (u32)(2 * r + 1);
    for (int i = -r; i <= r; i++) {
        u32 c = tmp[i < 0 ? 0 : i >= n ? n - 1 : i];
        sa += c >> 24; sr += (c >> 16) & 255; sg += (c >> 8) & 255; sb += c & 255;
    }
    for (int i = 0; i < n; i++) {
        px[(usize)i * st] = ((sa / w) << 24) | ((sr / w) << 16) | ((sg / w) << 8) | (sb / w);
        u32 o = tmp[i - r < 0 ? 0 : i - r], q = tmp[i + r + 1 >= n ? n - 1 : i + r + 1];
        sa += (q >> 24) - (o >> 24); sr += ((q >> 16) & 255) - ((o >> 16) & 255);
        sg += ((q >> 8) & 255) - ((o >> 8) & 255); sb += (q & 255) - (o & 255);
    }
}

static inline int clamp255(float v) { return v < 0 ? 0 : v > 255 ? 255 : (int)(v + 0.5f); }

/* matriz de cor 3x3 das funções de filtro (Filter Effects 1, 13.2) */
static void fx_matrix(int op, float v, float m[9]) {
    float s;
    switch (op) {
    case WFX_GRAYSCALE: s = 1 - v;
        m[0] = 0.2126f + 0.7874f * s; m[1] = 0.7152f - 0.7152f * s; m[2] = 0.0722f - 0.0722f * s;
        m[3] = 0.2126f - 0.2126f * s; m[4] = 0.7152f + 0.2848f * s; m[5] = 0.0722f - 0.0722f * s;
        m[6] = 0.2126f - 0.2126f * s; m[7] = 0.7152f - 0.7152f * s; m[8] = 0.0722f + 0.9278f * s; break;
    case WFX_SEPIA: s = 1 - v;
        m[0] = 0.393f + 0.607f * s; m[1] = 0.769f - 0.769f * s; m[2] = 0.189f - 0.189f * s;
        m[3] = 0.349f - 0.349f * s; m[4] = 0.686f + 0.314f * s; m[5] = 0.168f - 0.168f * s;
        m[6] = 0.272f - 0.272f * s; m[7] = 0.534f - 0.534f * s; m[8] = 0.131f + 0.869f * s; break;
    case WFX_SATURATE: s = v;
        m[0] = 0.213f + 0.787f * s; m[1] = 0.715f - 0.715f * s; m[2] = 0.072f - 0.072f * s;
        m[3] = 0.213f - 0.213f * s; m[4] = 0.715f + 0.285f * s; m[5] = 0.072f - 0.072f * s;
        m[6] = 0.213f - 0.213f * s; m[7] = 0.715f - 0.715f * s; m[8] = 0.072f + 0.928f * s; break;
    default: {   /* WFX_HUE */
        float a = v * 3.14159265f / 180.0f, c = fcos(a), n = fsin(a);
        m[0] = 0.213f + c * 0.787f - n * 0.213f; m[1] = 0.715f - c * 0.715f - n * 0.715f; m[2] = 0.072f - c * 0.072f + n * 0.928f;
        m[3] = 0.213f - c * 0.213f + n * 0.143f; m[4] = 0.715f + c * 0.285f + n * 0.140f; m[5] = 0.072f - c * 0.072f - n * 0.283f;
        m[6] = 0.213f - c * 0.213f - n * 0.787f; m[7] = 0.715f - c * 0.715f + n * 0.715f; m[8] = 0.072f + c * 0.928f + n * 0.072f;
    }
    }
}

/* está dentro da borda arredondada de raio r da caixa (x, y, w, h)? */
static bool in_round(int px, int py, int x, int y, int w, int h, float r) {
    if (r <= 0.5f) return true;
    float cx = px + 0.5f, cy = py + 0.5f, dx = 0, dy = 0;
    if (cx < x + r) dx = x + r - cx; else if (cx > x + w - r) dx = cx - (x + w - r);
    if (cy < y + r) dy = y + r - cy; else if (cy > y + h - r) dy = cy - (y + h - r);
    return dx * dx + dy * dy <= r * r;
}

/* aplica a lista de filtros ao que já foi pintado sob a caixa de borda (o "backdrop"), antes do fundo dela */
static void paint_backdrop(pctx_t *P, style_t *st, int x, int y, int w, int h, float r) {
    surface_t *s = P->s;
    int ax = x + s->ox, ay = y + s->oy;
    rect_t box = rect_intersect(rect_make(ax, ay, w, h), s->clip);
    if (rect_empty(box)) return;
    /* o desfoque lê além da caixa (3σ) para a borda não clarear; fora da superfície, repete a borda */
    float sig = 0;
    for (int i = 0; i < st->bdf_n; i++) if (st->bdf_op[i] == WFX_BLUR) sig += st->bdf_v[i];
    int ext = (int)(sig * 3 + 1);
    rect_t src = rect_intersect(rect_make(box.x - ext, box.y - ext, box.w + 2 * ext, box.h + 2 * ext),
                                rect_make(0, 0, s->w, s->h));
    if (src.w * src.h > 4 << 20) return;   /* backdrop gigante: não vale o custo */
    u32 *buf = kmalloc(sizeof(u32) * (usize)src.w * (usize)src.h);
    u32 *tmp = kmalloc(sizeof(u32) * (usize)MAX(src.w, src.h));
    if (!buf || !tmp) { kfree(buf); kfree(tmp); return; }
    for (int j = 0; j < src.h; j++) memcpy(buf + (usize)j * src.w, s->px + (usize)(src.y + j) * s->stride + src.x, sizeof(u32) * (usize)src.w);
    for (int i = 0; i < st->bdf_n; i++) {
        int op = st->bdf_op[i];
        float v = st->bdf_v[i];
        if (op == WFX_BLUR) {
            if (v < 0.5f) continue;
            /* três caixas de largura ~ sqrt(12σ²/3 + 1) */
            int bw = (int)(fsqrt(4 * v * v + 1));
            int rr = bw / 2;
            if (rr < 1) rr = 1;
            for (int pass = 0; pass < 3; pass++) {
                for (int j = 0; j < src.h; j++) box_blur_line(buf + (usize)j * src.w, src.w, 1, rr, tmp);
                for (int k = 0; k < src.w; k++) box_blur_line(buf + k, src.h, src.w, rr, tmp);
            }
            continue;
        }
        float m[9];
        bool mat = op == WFX_GRAYSCALE || op == WFX_SEPIA || op == WFX_SATURATE || op == WFX_HUE;
        if (mat) fx_matrix(op, v, m);
        for (usize q = 0; q < (usize)src.w * src.h; q++) {
            u32 c = buf[q];
            int a = (int)(c >> 24);
            if (!a) continue;
            /* os filtros trabalham sem pré-multiplicação */
            float R = ((c >> 16) & 255) * 255.0f / a, G = ((c >> 8) & 255) * 255.0f / a, B = (c & 255) * 255.0f / a, A = (float)a;
            switch (op) {
            case WFX_BRIGHTNESS: R *= v; G *= v; B *= v; break;
            case WFX_CONTRAST: R = (R - 127.5f) * v + 127.5f; G = (G - 127.5f) * v + 127.5f; B = (B - 127.5f) * v + 127.5f; break;
            case WFX_INVERT: R = R + (255 - 2 * R) * v; G = G + (255 - 2 * G) * v; B = B + (255 - 2 * B) * v; break;
            case WFX_OPACITY: A *= v; break;
            default: if (mat) {
                float r2 = m[0] * R + m[1] * G + m[2] * B, g2 = m[3] * R + m[4] * G + m[5] * B, b2 = m[6] * R + m[7] * G + m[8] * B;
                R = r2; G = g2; B = b2;
            }
            }
            int ia = clamp255(A);
            buf[q] = ((u32)ia << 24) | ((u32)(clamp255(R) * ia / 255) << 16) | ((u32)(clamp255(G) * ia / 255) << 8) | (u32)(clamp255(B) * ia / 255);
        }
    }
    for (int j = box.y; j < box.y + box.h; j++) {
        u32 *d = s->px + (usize)j * s->stride;
        const u32 *o = buf + (usize)(j - src.y) * src.w - src.x;
        for (int i = box.x; i < box.x + box.w; i++) if (in_round(i, j, ax, ay, w, h, r)) d[i] = o[i];
    }
    kfree(buf);
    kfree(tmp);
}

static void paint_bg(pctx_t *P, box_t *b) {
    style_t *st = b->st;
    if (!st || st->hidden) return;
    if (b->kind == B_LINES || b->kind == B_REPLACED) {
        if (b->kind == B_LINES) return;
    }
    int x = b->x + P->ox, y = b->y + P->oy, w = b->w, h = b->h;
    if (w <= 0 || h <= 0) return;
    float r = st->radius;
    if (r > MIN(w, h) / 2.0f) r = MIN(w, h) / 2.0f;
    bool is_root = b->node && (b->node->tag == T_HTML || b->node->tag == T_BODY);
    if (st->bdf_n && !is_root) paint_backdrop(P, st, x, y, w, h, r);
    if (st->shadow) paint_shadow(P, st, x, y, w, h, r);
    if (st->mask.url) {
        /* mask-image: o fundo só aparece pelo alfa da máscara (o caso dos ícones: cor de fundo + SVG de máscara) */
        if (C_A(st->bg)) layer_paint(P, &st->mask, b->maskim, x, y, w, h, st->bg);
    } else if (!is_root || !(C_A(st->bg) && (st->bg | 0xFF000000u) == P->d->canvas_bg)) {
        if (st->grad_bot) {
            gfx_round_rect_grad(P->s, x, y, w, h, r, st->grad_top, st->grad_bot);
        } else if (C_A(st->bg)) {
            if (r > 0.5f) gfx_round_rect(P->s, x, y, w, h, r, st->bg);
            else gfx_fill(P->s, x, y, w, h, st->bg);
        }
    }
    if (b->bgim && !st->mask.url) layer_paint(P, &st->bgi, b->bgim, x, y, w, h, 0);
    float *bw = b->b;
    if (!st->mask.url && (bw[0] > 0 || bw[1] > 0 || bw[2] > 0 || bw[3] > 0)) {
        bool uniform = bw[0] == bw[1] && bw[1] == bw[2] && bw[2] == bw[3] && st->bc[0] == st->bc[1] && st->bc[1] == st->bc[2] && st->bc[2] == st->bc[3];
        if (uniform && r > 0.5f) gfx_round_rect_stroke(P->s, x, y, w, h, r, bw[0], st->bc[0]);
        else {
            int t = (int)(bw[0] + 0.5f), rr = (int)(bw[1] + 0.5f), bb = (int)(bw[2] + 0.5f), l = (int)(bw[3] + 0.5f);
            if (bw[0] > 0 && !t) t = 1;
            if (bw[1] > 0 && !rr) rr = 1;
            if (bw[2] > 0 && !bb) bb = 1;
            if (bw[3] > 0 && !l) l = 1;
            if (t) gfx_fill(P->s, x, y, w, t, st->bc[0]);
            if (bb) gfx_fill(P->s, x, y + h - bb, w, bb, st->bc[2]);
            if (l) gfx_fill(P->s, x, y + t, l, h - t - bb, st->bc[3]);
            if (rr) gfx_fill(P->s, x + w - rr, y + t, rr, h - t - bb, st->bc[1]);
        }
    }
}

static void paint_marker(pctx_t *P, box_t *b) {
    if (!b->marker || !b->st || b->st->hidden) return;
    style_t *st = b->st;
    font_t *f = font_of(st);
    float sz = fsize(st);
    int base = first_baseline(b);
    if (!base) base = b->y + (int)(b->b[0] + b->p[0]) + text_ascent(f, sz);
    int cx = b->x + (int)(b->b[3] + b->p[3]) + P->ox;
    int by = base + P->oy;
    u32 col = st->color;
    char m = b->marker[0];
    if (m == 1 || m == 2 || m == 3) {
        float r = MAX(2.2f, sz * 0.17f);
        float mx = cx - sz * 0.75f, my = by - sz * 0.33f;
        if (m == 1) gfx_circle(P->s, mx, my, r, col);
        else if (m == 2) gfx_circle_stroke(P->s, mx, my, r, 1.1f, col);
        else gfx_fill(P->s, (int)(mx - r), (int)(my - r), (int)(r * 2), (int)(r * 2), col);
    } else {
        int tw = text_width(f, sz, b->marker);
        text_draw(P->s, f, sz, cx - tw - (int)(sz * 0.4f), by, col, b->marker);
    }
}

static void paint_replaced(pctx_t *P, box_t *b) {
    node_t *n = b->node;
    int x = b->x + (int)(b->b[3] + b->p[3]) + P->ox, y = b->y + (int)(b->b[0] + b->p[0]) + P->oy;
    int w = b->iw, h = b->ih;
    if (n->ctrl) {
        web_paint_control(P->u, P->d, n->ctrl, rect_make(x, y, w, h));
        return;
    }
    if (w <= 0 || h <= 0) return;
    if (n->tag == T_IFRAME) {
        if (n->frame && !b->st->hidden) frame_paint(n->frame, P->u, rect_make(x, y, w, h));
        return;
    }
    if (n->tag == T_CANVAS) {
        surface_t *cs = canvas_surface(n);
        if (cs && !b->st->hidden) gfx_blit_scaled(P->s, cs, x, y, w, h, 255);
        return;
    }
    img_t *im = n->img;
    if (im && im->state == IMG_OK && im->surf) {
        surface_t *src = im->surf;
        if (im->svg && (src->w != w || src->h != h)) {
            /* vetor: redesenha no tamanho exibido em vez de esticar o bitmap */
            if (!im->scaled || im->scaled->w != w || im->scaled->h != h) {
                surface_free(im->scaled);
                im->scaled = svg_render_ex(im->svg, im->svglen, w, h, im->svgcolor ? im->svgcolor : 0xFF000000u);
            }
            if (im->scaled) { gfx_blit_scaled(P->s, im->scaled, x, y, w, h, 255); return; }
        }
        if ((src->w > w * 2 || src->h > h * 2) && w > 0 && h > 0) {
            if (!im->scaled || im->scaled->w != w || im->scaled->h != h) {
                surface_free(im->scaled);
                im->scaled = image_scale(src, w, h);
            }
            if (im->scaled) src = im->scaled;
        }
        gfx_blit_scaled(P->s, src, x, y, w, h, 255);
        return;
    }
    /* espaço reservado */
    gfx_fill(P->s, x, y, w, h, RGBA(128, 128, 128, im && im->state == IMG_ERROR ? 18 : 30));
    if (im && im->state == IMG_ERROR) {
        gfx_rect(P->s, x, y, w, h, RGBA(128, 128, 128, 90));
        const char *alt = node_attr(n, "alt");
        if (alt && *alt && w > 12 && h > 10) {
            rect_t pc = surface_push_clip(P->s, rect_make(x + 2, y, w - 4, h));
            font_t *f = font_get(FONT_REGULAR);
            float sz = MIN(12.0f * P->d->zoom, (float)h - 4);
            text_draw(P->s, f, sz, x + 5, y + (h + text_ascent(f, sz) - text_descent(f, sz)) / 2, RGB(110, 110, 110), alt);
            surface_pop_clip(P->s, pc);
        }
    }
}

static void paint_lines(pctx_t *P, box_t *lb) {
    if (!lb->nlines) return;
    /* busca binária da primeira linha visível */
    int lo = 0, hi = lb->nlines - 1, first = lb->nlines;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        line_t *ln = &lb->lines[mid];
        if (ln->y + ln->h + 40 >= P->top) { first = mid; hi = mid - 1; }
        else lo = mid + 1;
    }
    for (int li = MAX(0, first - 1); li < lb->nlines; li++) {
        line_t *ln = &lb->lines[li];
        if (ln->y > P->bot + 40) break;
        for (int k = 0; k < ln->n; k++) {
            frag_t *f = &lb->frags[ln->first + k];
            style_t *st = f->st;
            if (f->atom) {
                if (f->bg && C_A(f->bg)) gfx_fill(P->s, f->x + P->ox, f->y + P->oy, f->w + f->sp, f->h, f->bg);
                paint_box(P, f->atom);
                continue;
            }
            if (!st || st->hidden) continue;
            int x = f->x + P->ox, base = f->base + P->oy;
            if (f->bg && C_A(f->bg)) {
                int A = st_asc(st), D = st_desc(st);
                int top = f->t ? f->y : f->base - A;
                int hh = f->t ? f->h : A + D;
                int bw = f->w + (k + 1 < ln->n ? f->sp : 0);
                gfx_fill(P->s, x, top + P->oy - 1, bw, hh + 2, f->bg);
            }
            if (!f->t) continue;
            u32 col = st->color;
            float sz = fsize(st);
            if (st->ahem) ahem_draw(P->s, st, x, base, col, f->t, f->len);
            else if (st->mono) mono_draw(P->s, sz, x, base, col, f->t, mono_count(f->t, f->len));
            else text_draw_n(P->s, font_of(st), sz, x, base, col, f->t, f->len);
            bool hov = P->hover && f->node && f->node->link == P->hover;
            if (st->underline || hov) {
                int th = MAX(1, (int)(sz / 14 + 0.5f));
                int uw = f->w + ((k + 1 < ln->n && lb->frags[ln->first + k + 1].node == f->node) ? f->sp : 0);
                gfx_fill(P->s, x, base + MAX(1, (int)(sz * 0.12f)), uw, th, col);
            }
            if (st->strike) {
                int th = MAX(1, (int)(sz / 14 + 0.5f));
                gfx_fill(P->s, x, base - (int)(sz * 0.3f), f->w + f->sp, th, col);
            }
        }
    }
}

/* deslocamento de transform/translate da caixa (só a translação; % da caixa de borda) */
void box_translation(box_t *b, int *dx, int *dy) {
    *dx = *dy = 0;
    style_t *st = b->st;
    if (!st || !st->has_tr || b->kind == B_LINES) return;
    for (int i = 0; i < 2; i++) if (st->has_tr & (1u << i)) { *dx += rl(st->tr_x[i], b->w); *dy += rl(st->tr_y[i], b->h); }
}
/* overflow diferente de visible recorta os filhos na caixa de preenchimento (CSS Overflow 3); html e body passam o
   overflow para a janela e não recortam */
static bool box_clips(box_t *b) {
    if (!b->st || !b->st->clip_overflow || b->kind == B_LINES || b->kind == B_REPLACED || !b->node) return false;
    return b->node->tag != T_HTML && b->node->tag != T_BODY;
}

static void paint_box(pctx_t *P, box_t *b) {
    int dx, dy;
    box_translation(b, &dx, &dy);
    if (dx || dy) { P->ox += dx; P->oy += dy; P->top -= dy; P->bot -= dy; }
    if (b->y > P->bot + 40 || b->ob < P->top - 40) goto out;
    if (b->kind == B_LINES) { paint_lines(P, b); goto out; }
    paint_bg(P, b);
    if (b->kind == B_REPLACED) { if (!b->st->hidden) paint_replaced(P, b); goto out; }
    if (b->marker) paint_marker(P, b);
    bool clip = box_clips(b);
    rect_t pc = {0};
    if (clip) {
        int cx = b->x + (int)b->b[3] + P->ox, cy = b->y + (int)b->b[0] + P->oy;
        int cw = b->w - (int)(b->b[1] + b->b[3]), ch = b->h - (int)(b->b[0] + b->b[2]);
        pc = surface_push_clip(P->s, rect_make(cx, cy, MAX(0, cw), MAX(0, ch)));
    }
    bool past = false;
    for (box_t *c = b->first; c; c = c->next) {
        if (c->abspos == 2) continue;   /* fixed: pintadas por último, presas à rolagem */
        if (!c->abspos) {
            if (past) continue;
            if (c->y > P->bot + 40 && c->kind != B_ROW) { past = true; continue; }
        }
        paint_box(P, c);
    }
    if (clip) surface_pop_clip(P->s, pc);
out:
    if (dx || dy) { P->ox -= dx; P->oy -= dy; P->top += dy; P->bot += dy; }
}

void doc_paint(doc_t *d, ui_t *u, rect_t view, int scroll, node_t *hover) {
    surface_t *s = u->s;
    gfx_fill(s, view.x, view.y, view.w, view.h, d->canvas_bg);
    if (!d->rootbox) return;
    rect_t pc = surface_push_clip(s, view);
    pctx_t P = {u, s, d, view.x, view.y - scroll, scroll, scroll + view.h, hover};
    paint_box(&P, d->rootbox);
    d->paint_scroll = scroll;
    if (d->nfixed) {
        pctx_t F = {u, s, d, view.x, view.y, 0, view.h, hover};
        for (int i = 0; i < d->nfixed; i++) paint_box(&F, d->fixed[i]);
    }
    surface_pop_clip(s, pc);
}

/* ============================================================ teste de clique */
/* caixa substituída (imagem, svg, iframe, controle) sob o ponto, inclusive dentro de inline-blocks */
static box_t *atom_in(box_t *b, int x, int y) {
    { int dx, dy; box_translation(b, &dx, &dy); x -= dx; y -= dy; }
    if (b->kind == B_REPLACED) return x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h ? b : NULL;
    if (y < b->y - 2 || y > b->ob + 2) return NULL;
    if (b->kind == B_LINES) {
        for (int i = 0; i < b->nfrags; i++) {
            frag_t *f = &b->frags[i];
            if (!f->atom) continue;
            box_t *r = atom_in(f->atom, x, y);
            if (r) return r;
        }
        return NULL;
    }
    for (box_t *c = b->first; c; c = c->next) { if (c->abspos == 2) continue; box_t *r = atom_in(c, x, y); if (r) return r; }
    return NULL;
}

box_t *doc_hit_atom(doc_t *d, int x, int y) {
    if (!d || !d->rootbox) return NULL;
    for (int i = d->nfixed - 1; i >= 0; i--) { box_t *r = atom_in(d->fixed[i], x, y - d->paint_scroll); if (r) return r; }
    return atom_in(d->rootbox, x, y);
}

static frag_t *hit_box(box_t *b, int x, int y, box_t **owner) {
    { int dx, dy; box_translation(b, &dx, &dy); x -= dx; y -= dy; }
    if (y < b->y - 2 || y > b->ob + 2) return NULL;
    if (b->kind == B_LINES) {
        int lo = 0, hi = b->nlines - 1;
        while (lo <= hi) {
            int mid = (lo + hi) / 2;
            line_t *ln = &b->lines[mid];
            if (y < ln->y) hi = mid - 1;
            else if (y >= ln->y + ln->h) lo = mid + 1;
            else {
                for (int k = 0; k < ln->n; k++) {
                    frag_t *f = &b->frags[ln->first + k];
                    if (x >= f->x && x < f->x + f->w + f->sp) {
                        if (f->atom && !(f->atom->kind == B_REPLACED)) {
                            frag_t *inner = hit_box(f->atom, x, y, owner);
                            if (inner) return inner;
                        }
                        if (owner) *owner = b;
                        return f;
                    }
                }
                break;
            }
        }
        /* fragmentos de átomos podem ser mais altos que a linha */
        for (int i = 0; i < b->nfrags; i++) {
            frag_t *f = &b->frags[i];
            if (f->atom && x >= f->x && x < f->x + f->w && y >= f->y && y < f->y + f->h) {
                if (f->atom->kind != B_REPLACED) { frag_t *inner = hit_box(f->atom, x, y, owner); if (inner) return inner; }
                if (owner) *owner = b;
                return f;
            }
        }
        return NULL;
    }
    frag_t *res = NULL;
    for (box_t *c = b->first; c; c = c->next) {
        if (c->abspos == 2) continue;   /* fixas: doc_hit testa com a rolagem */
        frag_t *r = hit_box(c, x, y, owner);
        if (r) res = r;
    }
    return res;
}

frag_t *doc_hit(doc_t *d, int x, int y, box_t **owner) {
    if (!d || !d->rootbox) return NULL;
    /* fixas ficam por cima e não rolam */
    for (int i = d->nfixed - 1; i >= 0; i--) {
        box_t *f = d->fixed[i];
        int fy = y - d->paint_scroll;
        if (x < f->x || x >= f->x + f->w || fy < f->y || fy >= f->y + f->h) continue;
        frag_t *r = hit_box(f, x, fy, owner);
        if (r) return r;
    }
    return hit_box(d->rootbox, x, y, owner);
}

int doc_anchor_y(doc_t *d, const char *name) {
    if (!d || !name || !*name) return -1;
    node_t *n = node_by_id(d->root, name);
    if (!n) return -1;
    for (node_t *p = n; p; ) {
        if (p->ay >= 0) return p->ay;
        if (p->first) p = p->first;
        else {
            while (p && !p->next && p != n) p = p->parent;
            if (!p || p == n) break;
            p = p->next;
        }
    }
    return -1;
}
