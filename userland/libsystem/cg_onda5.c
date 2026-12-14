/*
 * mOS CoreGraphics — onda 5 da cobertura.
 *
 * 1. Cópia de um grafo de objetos de um PDF lido (CGPDFDictionaryRef, do cgpdf.c) para o PDF que o CGPDFContext
 *    grava (coregraphics_pdf.inc). É o que sustenta CGPDFContextSetParentTree e CGPDFContextSetIDTree
 *    (CGPDFContext.h): o app passa a ParentTree / IDTree de um documento marcado e o contexto as escreve no
 *    StructTreeRoot do documento novo.
 *    A cópia é feita na hora da chamada (o dicionário só vive enquanto o documento de origem vive) e vira uma lista
 *    de objetos com marcadores no lugar das referências; no fechamento o gravador dá números aos objetos e os
 *    marcadores viram "N 0 R". Regras da cópia:
 *      - objeto indireto da origem → objeto indireto novo (o mesmo objeto da origem é copiado uma vez só, então
 *        ciclos como /P → pai → /K → filho terminam);
 *      - página da origem → a página de mesmo índice do documento novo (null se o documento novo tem menos páginas);
 *        a página não é copiada (o conteúdo dela é o que o app desenhou no contexto);
 *      - o StructTreeRoot da origem → o StructTreeRoot do documento novo;
 *      - stream: dicionário copiado (menos /Length) e os bytes crus, com os filtros de origem;
 *      - strings: cifradas com a chave do objeto novo quando o documento novo tem senha.
 * 2. CGContextSetFontRenderingStyle / GetFontRenderingStyle / GetAllowedFontRenderingStyle: o estilo é a soma dos
 *    bits "Should*" de fonte do contexto (os mesmos de CGContextSetShouldAntialiasFonts etc., coregraphics.c) e o
 *    permitido é a dos bits "Allows*".
 */
#include "foundation.h"
#include "libc.h"
#include "pdf_core.h"
#include <stdbool.h>

/* ---------------------------------------------------------------- buffer */
typedef struct { u8 *b; size_t n, cap; } cg5_buf;
static void b5_put(cg5_buf *p, const void *d, size_t n) {
    if (!n) return;
    if (p->n + n > p->cap) {
        size_t c = p->cap ? p->cap * 2 : 128;
        while (c < p->n + n) c *= 2;
        u8 *x = realloc(p->b, c);
        if (!x) return;
        p->b = x; p->cap = c;
    }
    memcpy(p->b + p->n, d, n);
    p->n += n;
}
static void b5_s(cg5_buf *p, const char *s) { b5_put(p, s, strlen(s)); }
static void b5_c(cg5_buf *p, u8 c) { b5_put(p, &c, 1); }
static void b5_u32(cg5_buf *p, u32 v) { u8 t[4] = {(u8)v, (u8)(v >> 8), (u8)(v >> 16), (u8)(v >> 24)}; b5_put(p, t, 4); }
static u32 b5_rd32(const u8 *s) { return (u32)s[0] | (u32)s[1] << 8 | (u32)s[2] << 16 | (u32)s[3] << 24; }
static void b5_int(cg5_buf *p, long long v) {
    char t[24];
    int k = 0;
    unsigned long long u = v < 0 ? (unsigned long long)(-(v + 1)) + 1 : (unsigned long long)v;
    do { t[k++] = (char)('0' + u % 10); u /= 10; } while (u);
    if (v < 0) t[k++] = '-';
    while (k) b5_c(p, (u8)t[--k]);
}
/* real do PDF: até 6 casas, sem zeros à direita e sem expoente */
static void b5_real(cg5_buf *p, double v) {
    if (v != v) v = 0;
    if (v > 1e15) v = 1e15;
    if (v < -1e15) v = -1e15;
    long long m = (long long)(v * 1000000.0 + (v < 0 ? -0.5 : 0.5));
    if (m < 0) { b5_c(p, '-'); m = -m; }
    b5_int(p, m / 1000000);
    long long f = m % 1000000;
    if (!f) return;
    char t[7];
    for (int i = 5; i >= 0; i--) { t[i] = (char)('0' + f % 10); f /= 10; }
    int e = 6;
    while (e > 0 && t[e - 1] == '0') e--;
    b5_c(p, '.');
    b5_put(p, t, (size_t)e);
}
static void b5_name(cg5_buf *p, const char *s) {
    static const char hx[] = "0123456789ABCDEF";
    b5_c(p, '/');
    for (; s && *s; s++) {
        u8 c = (u8)*s;
        int regular = c > 0x20 && c < 0x7F && !strchr("()<>[]{}/%#", c);
        if (regular) b5_c(p, c);
        else { b5_c(p, '#'); b5_c(p, (u8)hx[c >> 4]); b5_c(p, (u8)hx[c & 15]); }
    }
}

/* ---------------------------------------------------------------- captura */
enum { M5_REF = 1, M5_PAGE = 3, M5_ROOT = 4, M5_STR = 5 };
typedef struct { cg5_buf body; int stream; u8 *data; size_t dlen; } cg5_obj;
typedef struct cg5_pdfgraph {
    cg5_obj *o; int n, cap;
    u32 *hkey; int *hval; int hcap;      /* número do objeto na origem → índice local */
    pdf_doc *doc;
    pdf_obj **pages; int npages;
    int queue;                           /* próximo objeto local a preencher */
    u32 *qnum;                           /* número de origem de cada objeto local (0 = o dicionário raiz) */
    int fail;
} cg5_pdfgraph;
#define CG5_MAX_OBJS 200000

static int g5_newobj(cg5_pdfgraph *g, u32 num) {
    if (g->n >= CG5_MAX_OBJS) { g->fail = 1; return -1; }
    if (g->n + 1 > g->cap) {
        int c = g->cap ? g->cap * 2 : 64;
        cg5_obj *x = realloc(g->o, (size_t)c * sizeof *x);
        if (!x) { g->fail = 1; return -1; }
        g->o = x;
        u32 *q = realloc(g->qnum, (size_t)c * sizeof *q);
        if (!q) { g->fail = 1; return -1; }
        g->qnum = q;
        g->cap = c;
    }
    memset(&g->o[g->n], 0, sizeof g->o[g->n]);
    g->qnum[g->n] = num;
    return g->n++;
}
static int g5_rehash(cg5_pdfgraph *g) {
    int nc = g->hcap ? g->hcap * 2 : 256;
    u32 *k = calloc((size_t)nc, sizeof *k);
    int *v = calloc((size_t)nc, sizeof *v);
    if (!k || !v) { free(k); free(v); return 0; }
    for (int i = 0; i < g->hcap; i++)
        if (g->hkey[i]) {
            u32 h = (g->hkey[i] * 2654435761u) & (u32)(nc - 1);
            while (k[h]) h = (h + 1) & (u32)(nc - 1);
            k[h] = g->hkey[i]; v[h] = g->hval[i];
        }
    free(g->hkey); free(g->hval);
    g->hkey = k; g->hval = v; g->hcap = nc;
    return 1;
}
/* índice local do objeto indireto num (cria e põe na fila se é novo) */
static int g5_local(cg5_pdfgraph *g, u32 num) {
    if ((g->n + 1) * 2 > g->hcap && !g5_rehash(g)) { g->fail = 1; return -1; }
    u32 key = num + 1, h = (key * 2654435761u) & (u32)(g->hcap - 1);
    while (g->hkey[h]) {
        if (g->hkey[h] == key) return g->hval[h];
        h = (h + 1) & (u32)(g->hcap - 1);
    }
    int i = g5_newobj(g, num);
    if (i < 0) return -1;
    g->hkey[h] = key; g->hval[h] = i;
    return i;
}
static int g5_page_index(cg5_pdfgraph *g, pdf_obj *r) {
    for (int i = 0; i < g->npages; i++) if (g->pages[i] == r) return i;
    return -1;
}
static int g5_is_type(cg5_pdfgraph *g, pdf_obj *r, const char *t) {
    if (!r || r->type != PO_DICT) return 0;
    const char *n = pdf_name(pdf_dict_get(g->doc, r, "Type"));
    return n && !strcmp(n, t);
}
static void g5_value(cg5_pdfgraph *g, cg5_buf *b, pdf_obj *o, int depth);
static void g5_dict_entries(cg5_pdfgraph *g, cg5_buf *b, pdf_obj *d, int depth, const char *skip) {
    for (u32 i = 0; i < d->n; i++) {
        if (skip && !strcmp(d->v.dict.keys[i], skip)) continue;
        b5_c(b, ' ');
        b5_name(b, d->v.dict.keys[i]);
        b5_c(b, ' ');
        g5_value(g, b, d->v.dict.vals[i], depth + 1);
    }
}
static void g5_value(cg5_pdfgraph *g, cg5_buf *b, pdf_obj *o, int depth) {
    if (!o || depth > 64 || g->fail) { b5_s(b, "null"); return; }
    switch (o->type) {
    case PO_BOOL: b5_s(b, o->v.b ? "true" : "false"); break;
    case PO_INT: b5_int(b, (long long)o->v.i); break;
    case PO_REAL: b5_real(b, o->v.r); break;
    case PO_NAME: b5_name(b, o->v.name); break;
    case PO_STRING: b5_c(b, M5_STR); b5_u32(b, o->n); b5_put(b, o->v.str, o->n); break;
    case PO_ARRAY:
        b5_c(b, '[');
        for (u32 i = 0; i < o->n; i++) { if (i) b5_c(b, ' '); g5_value(g, b, o->v.arr[i], depth + 1); }
        b5_c(b, ']');
        break;
    case PO_DICT:
        b5_s(b, "<<");
        g5_dict_entries(g, b, o, depth, 0);
        b5_s(b, " >>");
        break;
    case PO_REF: {
        pdf_obj *r = pdf_resolve(g->doc, o);
        if (!r || r->type == PO_NULL) { b5_s(b, "null"); break; }
        int pg = g5_page_index(g, r);
        if (pg >= 0) { b5_c(b, M5_PAGE); b5_u32(b, (u32)pg); break; }
        if (g5_is_type(g, r, "StructTreeRoot")) { b5_c(b, M5_ROOT); break; }
        int li = g5_local(g, o->v.ref.num);
        if (li < 0) { b5_s(b, "null"); break; }
        b5_c(b, M5_REF); b5_u32(b, (u32)li);
        break;
    }
    default: b5_s(b, "null"); break;        /* stream direto não existe na norma; PO_NULL e operadores */
    }
}
/* preenche o objeto local i a partir do objeto indireto de origem */
static void g5_fill(cg5_pdfgraph *g, int i) {
    pdf_obj *r = pdf_get_object(g->doc, g->qnum[i]);
    cg5_buf b = {0};
    if (r && r->type == PO_STREAM) {
        pdf_obj *d = r->v.stream.dict;
        size_t n = 0;
        const u8 *raw = pdf_stream_raw(g->doc, r, &n);
        u8 *copy = 0;
        if (raw && n) { copy = malloc(n); if (copy) memcpy(copy, raw, n); else n = 0; }
        if (d && d->type == PO_DICT) g5_dict_entries(g, &b, d, 0, "Length");
        g->o[i].stream = 1;
        g->o[i].data = copy;
        g->o[i].dlen = copy ? n : 0;
    } else g5_value(g, &b, r, 0);
    g->o[i].body = b;                    /* g->o pode ter mudado de lugar durante g5_value */
}

void cx_cg5_pdf_free(cg5_pdfgraph *g) {
    if (!g) return;
    for (int i = 0; i < g->n; i++) { free(g->o[i].body.b); free(g->o[i].data); }
    free(g->o); free(g->qnum); free(g->hkey); free(g->hval); free(g->pages);
    free(g);
}
/* dict: CGPDFDictionaryRef de um documento aberto pelo cgpdf.c. NULL se não é dicionário ou faltou memória. */
cg5_pdfgraph *cx_cg5_pdf_capture(void *dict) {
    pdf_obj *d = dict;
    if (!d || !d->ext) return 0;
    pdf_doc *doc = d->ext;
    d = pdf_resolve(doc, d);
    if (!d || d->type != PO_DICT) return 0;
    cg5_pdfgraph *g = calloc(1, sizeof *g);
    if (!g) return 0;
    g->doc = doc;
    int np = pdf_page_count(doc);
    if (np > 0 && (g->pages = malloc((size_t)np * sizeof *g->pages))) {
        g->npages = np;
        for (int i = 0; i < np; i++) g->pages[i] = pdf_page(doc, i);
    }
    if (g5_newobj(g, 0) != 0) { cx_cg5_pdf_free(g); return 0; }
    cg5_buf b = {0};
    g5_value(g, &b, d, 0);
    g->o[0].body = b;
    for (int i = 1; i < g->n && !g->fail; i++) g5_fill(g, i);
    if (g->fail) { cx_cg5_pdf_free(g); return 0; }
    return g;
}

/* ---------------------------------------------------------------- emissão */
typedef struct {
    void *ctx;
    int (*newid)(void *ctx);
    void (*objkey)(void *ctx, int id, u8 *key, int *kl);   /* kl = 0: documento sem cifra */
    void (*emit)(void *ctx, int id, const u8 *body, size_t n);   /* corpo sem "N 0 obj" / "endobj" */
    const int *page_ids; int npages;
    int root_id;                         /* StructTreeRoot do documento novo */
} cg5_pdfsink;

static void e5_ref(cg5_buf *o, int id) { b5_int(o, id); b5_s(o, " 0 R"); }
static void e5_expand(const cg5_buf *in, cg5_buf *out, const int *ids, int nids, int self, const cg5_pdfsink *s) {
    static const char hx[] = "0123456789ABCDEF";
    u8 key[16]; int kl = 0;
    if (s->objkey) s->objkey(s->ctx, self, key, &kl);
    for (size_t i = 0; i < in->n;) {
        u8 c = in->b[i];
        if (c == M5_REF && i + 5 <= in->n) {
            u32 li = b5_rd32(in->b + i + 1);
            if ((int)li < nids && ids[li]) e5_ref(out, ids[li]); else b5_s(out, "null");
            i += 5;
        } else if (c == M5_PAGE && i + 5 <= in->n) {
            u32 pg = b5_rd32(in->b + i + 1);
            if ((int)pg < s->npages) e5_ref(out, s->page_ids[pg]); else b5_s(out, "null");
            i += 5;
        } else if (c == M5_ROOT) {
            if (s->root_id) e5_ref(out, s->root_id); else b5_s(out, "null");
            i++;
        } else if (c == M5_STR && i + 5 <= in->n) {
            u32 n = b5_rd32(in->b + i + 1);
            const u8 *src = in->b + i + 5;
            if (i + 5 + n > in->n) break;
            u8 *t = malloc(n ? n : 1);
            if (!t) break;
            memcpy(t, src, n);
            if (kl) pdf_rc4(key, (size_t)kl, t, n);
            b5_c(out, '<');
            for (u32 k = 0; k < n; k++) { b5_c(out, (u8)hx[t[k] >> 4]); b5_c(out, (u8)hx[t[k] & 15]); }
            b5_c(out, '>');
            free(t);
            i += 5 + n;
        } else { b5_c(out, c); i++; }
    }
}
/* escreve o grafo: o dicionário raiz sai no objeto id0 (já reservado pelo gravador), os outros em ids novos */
void cx_cg5_pdf_emit(cg5_pdfgraph *g, int id0, const cg5_pdfsink *s) {
    if (!g || !s || !s->emit || !s->newid) return;
    int *ids = calloc((size_t)g->n, sizeof *ids);
    if (!ids) return;
    ids[0] = id0;
    for (int i = 1; i < g->n; i++) ids[i] = s->newid(s->ctx);
    for (int i = 0; i < g->n; i++) {
        cg5_buf out = {0};
        if (g->o[i].stream) {
            b5_s(&out, "<<");
            e5_expand(&g->o[i].body, &out, ids, g->n, ids[i], s);
            b5_s(&out, " /Length "); b5_int(&out, (long long)g->o[i].dlen); b5_s(&out, " >>\nstream\n");
            if (g->o[i].dlen) {
                size_t at = out.n;
                b5_put(&out, g->o[i].data, g->o[i].dlen);
                u8 key[16]; int kl = 0;
                if (s->objkey) s->objkey(s->ctx, ids[i], key, &kl);
                if (kl && out.n == at + g->o[i].dlen) pdf_rc4(key, (size_t)kl, out.b + at, g->o[i].dlen);
            }
            b5_s(&out, "\nendstream");
        } else e5_expand(&g->o[i].body, &out, ids, g->n, ids[i], s);
        if (out.n) s->emit(s->ctx, ids[i], out.b, out.n);
        free(out.b);
    }
    free(ids);
}

/* ---------------------------------------------------------------- estilo de renderização de fonte
 * CGFontRenderingStyle: 1 antisserrilhado, 2 suavização, 4 posição subpixel, 8 quantização subpixel, 0x200
 * "plataforma". O mOS guarda os quatro primeiros no contexto; o bit de plataforma não muda o desenho aqui e não
 * é guardado. */
void CGContextSetShouldAntialiasFonts(void *c, int v);
void CGContextSetShouldSmoothFonts(void *c, int v);
void CGContextSetShouldSubpixelPositionFonts(void *c, int v);
void CGContextSetShouldSubpixelQuantizeFonts(void *c, int v);
bool CGContextGetShouldAntialiasFonts(void *c);
bool CGContextGetShouldSmoothFonts(void *c);
bool CGContextGetShouldSubpixelPositionFonts(void *c);
bool CGContextGetShouldSubpixelQuantizeFonts(void *c);
bool CGContextGetAllowsAntialiasing(void *c);
bool CGContextGetAllowsFontSmoothing(void *c);
bool CGContextGetAllowsFontSubpixelPositioning(void *c);
bool CGContextGetAllowsFontSubpixelQuantization(void *c);
void CGContextSetFontRenderingStyle(void *c, u32 style) {
    if (!c) return;
    CGContextSetShouldAntialiasFonts(c, (style & 1) != 0);
    CGContextSetShouldSmoothFonts(c, (style & 2) != 0);
    CGContextSetShouldSubpixelPositionFonts(c, (style & 4) != 0);
    CGContextSetShouldSubpixelQuantizeFonts(c, (style & 8) != 0);
}
u32 CGContextGetFontRenderingStyle(void *c) {
    if (!c) return 0;
    return (CGContextGetShouldAntialiasFonts(c) ? 1u : 0) | (CGContextGetShouldSmoothFonts(c) ? 2u : 0) |
           (CGContextGetShouldSubpixelPositionFonts(c) ? 4u : 0) | (CGContextGetShouldSubpixelQuantizeFonts(c) ? 8u : 0);
}
u32 CGContextGetAllowedFontRenderingStyle(void *c) {
    if (!c) return 0;
    return (CGContextGetAllowsAntialiasing(c) ? 1u : 0) | (CGContextGetAllowsFontSmoothing(c) ? 2u : 0) |
           (CGContextGetAllowsFontSubpixelPositioning(c) ? 4u : 0) | (CGContextGetAllowsFontSubpixelQuantization(c) ? 8u : 0);
}
