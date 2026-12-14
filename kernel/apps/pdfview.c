/* mOS — Pré-Visualização: documentos PDF.
 *
 * O arquivo é aberto pelo leitor de PDF do libSystem compilado no kernel (pdf_kernel.c: xref, object streams,
 * filtros, criptografia) e cada página é desenhada por este interpretador de conteúdo, feito para o mOS:
 *  - estado gráfico com q/Q e cm, cores cinza/RGB/CMYK (g rg k, cs/sc/scn com Indexed), espessura de linha;
 *  - caminhos (m l c v y h re) preenchidos com as regras não-zero e par-ímpar, com antisserrilhado, e traçados;
 *    o recorte (W/W*) vale como o retângulo que envolve o caminho;
 *  - texto (BT/ET, Tf Tc Tw Tz TL Ts Tr, Td TD Tm T*, Tj TJ ' "): cada caractere fica na posição que as larguras do
 *    PDF mandam (/Widths, ou /W e /DW das fontes CID), desenhado com a fonte do sistema; o texto vira Unicode pelo
 *    /ToUnicode, pela /Encoding (WinAnsi, MacRoman, Standard e /Differences com os nomes de glifo) ou Identity;
 *  - imagens (Do e BI/ID/EI): JPEG (DCTDecode) pelo decodificador do kernel e amostras cruas (Flate, LZW...) de 1, 2,
 *    4 e 8 bits em cinza, RGB, CMYK, ICCBased e Indexed, máscaras (ImageMask) e SMask; form XObjects com /Matrix.
 * O que fica de fora nesta versão: as fontes embutidas (o desenho do glifo é o da fonte do sistema, nas posições
 * certas), sombreados e padrões (sh, pattern), transparência de grupo e anotações.
 *
 * Interface: páginas em rolagem contínua, miniaturas na barra lateral, zoom (ajustar à largura, ⌘+ ⌘− ⌘0),
 * busca no texto (⌘F, Enter vai para a próxima página com o termo), copiar o texto da página, senha de documento
 * cifrado e informações do documento. */
#include "kit.h"
#include "userland/libsystem/pdf_core.h"

extern app_t app_visualizador;

pdf_obj *pdfk_lex_next(pdf_lexer *L, void **tmp);
pdf_obj *pdfk_lex_inline_image(pdf_lexer *L, void **tmp);
void pdfk_tmp_free(void *tmp);

/* ================================================================ matrizes (convenção do PDF: [a b c d e f]) */
typedef struct { double a, b, c, d, e, f; } mtx_t;
static const mtx_t MTX_ID = {1, 0, 0, 1, 0, 0};
static mtx_t mt_mul(mtx_t A, mtx_t B) {   /* A depois B */
    mtx_t r = {A.a * B.a + A.b * B.c, A.a * B.b + A.b * B.d, A.c * B.a + A.d * B.c, A.c * B.b + A.d * B.d,
               A.e * B.a + A.f * B.c + B.e, A.e * B.b + A.f * B.d + B.f};
    return r;
}
static void mt_apply(const mtx_t *m, double x, double y, double *ox, double *oy) { *ox = m->a * x + m->c * y + m->e; *oy = m->b * x + m->d * y + m->f; }
static double mt_scale(const mtx_t *m) { double det = m->a * m->d - m->b * m->c; return kit_sqrt(det < 0 ? -det : det); }
static bool mt_invert(const mtx_t *m, mtx_t *o) {
    double det = m->a * m->d - m->b * m->c;
    if (det > -1e-12 && det < 1e-12) return false;
    o->a = m->d / det; o->b = -m->b / det; o->c = -m->c / det; o->d = m->a / det;
    o->e = -(o->a * m->e + o->c * m->f); o->f = -(o->b * m->e + o->d * m->f);
    return true;
}

/* ================================================================ preenchimento de caminhos (varredura, 4 sub-linhas) */
typedef struct { float x0, y0, x1, y1; int dir; } edge_t;
typedef struct { float *xy; int n, cap; int *sub; int nsub, capsub; } path_t;   /* pontos em pixels; sub = início de cada subcaminho */

static void path_reset(path_t *p) { p->n = 0; p->nsub = 0; }
static void path_free(path_t *p) { kfree(p->xy); kfree(p->sub); memset(p, 0, sizeof *p); }
static void path_pt(path_t *p, float x, float y) {
    if (p->n == p->cap) { int nc = p->cap ? p->cap * 2 : 256; float *n = krealloc(p->xy, (usize)nc * 2 * sizeof(float)); if (!n) return; p->xy = n; p->cap = nc; }
    p->xy[p->n * 2] = x; p->xy[p->n * 2 + 1] = y; p->n++;
}
static void path_move(path_t *p, float x, float y) {
    if (p->nsub && p->sub[p->nsub - 1] == p->n - 1) { p->xy[(p->n - 1) * 2] = x; p->xy[(p->n - 1) * 2 + 1] = y; return; }   /* m m: fica o último */
    if (p->nsub == p->capsub) { int nc = p->capsub ? p->capsub * 2 : 32; int *n = krealloc(p->sub, (usize)nc * sizeof(int)); if (!n) return; p->sub = n; p->capsub = nc; }
    p->sub[p->nsub++] = p->n;
    path_pt(p, x, y);
}
static void path_bbox(const path_t *p, float *x0, float *y0, float *x1, float *y1) {
    *x0 = *y0 = 1e30f; *x1 = *y1 = -1e30f;
    for (int i = 0; i < p->n; i++) {
        float x = p->xy[i * 2], y = p->xy[i * 2 + 1];
        if (x < *x0) *x0 = x; if (x > *x1) *x1 = x; if (y < *y0) *y0 = y; if (y > *y1) *y1 = y;
    }
}

static int edge_cmp_y(const edge_t *a, const edge_t *b) { return a->y0 < b->y0 ? -1 : a->y0 > b->y0; }
static void sort_edges(edge_t *e, int n) {   /* shell sort por y0 */
    for (int gap = n / 2; gap > 0; gap /= 2)
        for (int i = gap; i < n; i++) { edge_t t = e[i]; int j = i; while (j >= gap && edge_cmp_y(&e[j - gap], &t) > 0) { e[j] = e[j - gap]; j -= gap; } e[j] = t; }
}

static void fill_path(surface_t *s, const path_t *p, bool evenodd, u32 color, rect_t clip) {
    if (!s || p->n < 3 || !p->nsub) return;
    float bx0, by0, bx1, by1;
    path_bbox(p, &bx0, &by0, &bx1, &by1);
    rect_t r = rect_intersect(clip, rect_make(0, 0, s->w, s->h));
    int X0 = MAX(r.x, (int)bx0 - 1), X1 = MIN(r.x + r.w, (int)bx1 + 2), Y0 = MAX(r.y, (int)by0 - 1), Y1 = MIN(r.y + r.h, (int)by1 + 2);
    if (X0 >= X1 || Y0 >= Y1) return;
    /* arestas de todos os subcaminhos (fechados) */
    edge_t *E = kmalloc((usize)(p->n + p->nsub) * sizeof(edge_t));
    if (!E) return;
    int ne = 0;
    for (int k = 0; k < p->nsub; k++) {
        int a = p->sub[k], b = k + 1 < p->nsub ? p->sub[k + 1] : p->n;
        for (int i = a; i < b; i++) {
            int j = i + 1 < b ? i + 1 : a;
            float x0 = p->xy[i * 2], y0 = p->xy[i * 2 + 1], x1 = p->xy[j * 2], y1 = p->xy[j * 2 + 1];
            if (y0 == y1) continue;
            edge_t *e = &E[ne++];
            if (y0 < y1) { e->x0 = x0; e->y0 = y0; e->x1 = x1; e->y1 = y1; e->dir = 1; }
            else { e->x0 = x1; e->y0 = y1; e->x1 = x0; e->y1 = y0; e->dir = -1; }
        }
    }
    sort_edges(E, ne);
    int W = X1 - X0;
    float *cov = kcalloc((usize)W + 2, sizeof(float));
    int *act = kmalloc((usize)(ne + 1) * sizeof(int));
    struct xing { float x; int d; } *xs = kmalloc((usize)(ne + 1) * sizeof(struct xing));
    if (!cov || !act || !xs) { kfree(E); kfree(cov); kfree(act); kfree(xs); return; }
    int nact = 0, next = 0;
    u32 a0 = color >> 24;
    for (int y = Y0; y < Y1; y++) {
        bool any = false;
        for (int sub = 0; sub < 4; sub++) {
            float sy = y + (sub + 0.5f) * 0.25f;
            while (next < ne && E[next].y0 <= sy) act[nact++] = next++;
            int nx = 0;
            for (int i = 0; i < nact;) {
                edge_t *e = &E[act[i]];
                if (e->y1 <= sy) { act[i] = act[--nact]; continue; }
                if (e->y0 <= sy) { xs[nx].x = e->x0 + (sy - e->y0) * (e->x1 - e->x0) / (e->y1 - e->y0); xs[nx].d = e->dir; nx++; }
                i++;
            }
            for (int i = 1; i < nx; i++) { struct xing t = xs[i]; int j = i; while (j > 0 && xs[j - 1].x > t.x) { xs[j] = xs[j - 1]; j--; } xs[j] = t; }
            int wind = 0;
            for (int i = 0; i + 1 < nx; i++) {
                wind += xs[i].d;
                bool in = evenodd ? (wind & 1) : wind != 0;
                if (!in) continue;
                float xa = xs[i].x - X0, xb = xs[i + 1].x - X0;
                if (xa < 0) xa = 0;
                if (xb > W) xb = (float)W;
                if (xb <= xa) continue;
                int ia = (int)xa, ib = (int)xb;
                any = true;
                if (ia == ib) { cov[ia] += (xb - xa) * 0.25f; continue; }
                cov[ia] += (ia + 1 - xa) * 0.25f;
                for (int k = ia + 1; k < ib; k++) cov[k] += 0.25f;
                if (ib < W) cov[ib] += (xb - ib) * 0.25f;
            }
        }
        if (!any) continue;
        for (int x = 0; x < W; x++) {
            if (cov[x] <= 0) continue;
            int c = (int)(cov[x] * 255 + 0.5f);
            if (c > 255) c = 255;
            if (a0 != 255) c = c * (int)a0 / 255;
            if (c >= 255) s->px[(usize)y * s->stride + X0 + x] = color | 0xFF000000u;
            else if (c > 0) gfx_pixel(s, X0 + x, y, color | 0xFF000000u, c);
            cov[x] = 0;
        }
    }
    kfree(E); kfree(cov); kfree(act); kfree(xs);
}

/* ================================================================ fontes: códigos → Unicode e larguras */
static const char *const ascii_names[95] = {
    "space", "exclam", "quotedbl", "numbersign", "dollar", "percent", "ampersand", "quotesingle", "parenleft", "parenright",
    "asterisk", "plus", "comma", "hyphen", "period", "slash", "zero", "one", "two", "three", "four", "five", "six", "seven",
    "eight", "nine", "colon", "semicolon", "less", "equal", "greater", "question", "at", "A", "B", "C", "D", "E", "F", "G",
    "H", "I", "J", "K", "L", "M", "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z", "bracketleft",
    "backslash", "bracketright", "asciicircum", "underscore", "grave", "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k",
    "l", "m", "n", "o", "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z", "braceleft", "bar", "braceright", "asciitilde"};
static const char *const latin1_names[96] = {
    "nbspace", "exclamdown", "cent", "sterling", "currency", "yen", "brokenbar", "section", "dieresis", "copyright",
    "ordfeminine", "guillemotleft", "logicalnot", "sfthyphen", "registered", "macron", "degree", "plusminus", "twosuperior",
    "threesuperior", "acute", "mu", "paragraph", "periodcentered", "cedilla", "onesuperior", "ordmasculine", "guillemotright",
    "onequarter", "onehalf", "threequarters", "questiondown", "Agrave", "Aacute", "Acircumflex", "Atilde", "Adieresis", "Aring",
    "AE", "Ccedilla", "Egrave", "Eacute", "Ecircumflex", "Edieresis", "Igrave", "Iacute", "Icircumflex", "Idieresis", "Eth",
    "Ntilde", "Ograve", "Oacute", "Ocircumflex", "Otilde", "Odieresis", "multiply", "Oslash", "Ugrave", "Uacute", "Ucircumflex",
    "Udieresis", "Yacute", "Thorn", "germandbls", "agrave", "aacute", "acircumflex", "atilde", "adieresis", "aring", "ae",
    "ccedilla", "egrave", "eacute", "ecircumflex", "edieresis", "igrave", "iacute", "icircumflex", "idieresis", "eth", "ntilde",
    "ograve", "oacute", "ocircumflex", "otilde", "odieresis", "divide", "oslash", "ugrave", "uacute", "ucircumflex", "udieresis",
    "yacute", "thorn", "ydieresis"};
static const struct { const char *n; u16 u; } extra_names[] = {
    {"quoteright", 0x2019}, {"quoteleft", 0x2018}, {"quotedblleft", 0x201C}, {"quotedblright", 0x201D}, {"quotesinglbase", 0x201A},
    {"quotedblbase", 0x201E}, {"endash", 0x2013}, {"emdash", 0x2014}, {"bullet", 0x2022}, {"ellipsis", 0x2026}, {"fi", 0xFB01},
    {"fl", 0xFB02}, {"ff", 0xFB00}, {"ffi", 0xFB03}, {"ffl", 0xFB04}, {"minus", 0x2212}, {"trademark", 0x2122}, {"Euro", 0x20AC},
    {"dagger", 0x2020}, {"daggerdbl", 0x2021}, {"perthousand", 0x2030}, {"dotlessi", 0x131}, {"florin", 0x192}, {"OE", 0x152},
    {"oe", 0x153}, {"Scaron", 0x160}, {"scaron", 0x161}, {"Zcaron", 0x17D}, {"zcaron", 0x17E}, {"Ydieresis", 0x178},
    {"guilsinglleft", 0x2039}, {"guilsinglright", 0x203A}, {"circumflex", 0x2C6}, {"tilde", 0x2DC}, {"space", 0x20},
    {"nonbreakingspace", 0xA0}, {"softhyphen", 0xAD}, {"middot", 0xB7}, {"Delta", 0x2206}, {"Omega", 0x3A9}, {"pi", 0x3C0},
    {"mu", 0xB5}, {"notequal", 0x2260}, {"lessequal", 0x2264}, {"greaterequal", 0x2265}, {"infinity", 0x221E}, {"arrowright", 0x2192},
    {"arrowleft", 0x2190}, {"checkmark", 0x2713}, {"fraction", 0x2044}, {"lozenge", 0x25CA}, {"radical", 0x221A}};
static const u16 winansi_hi[32] = {0x20AC, 0, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160, 0x2039, 0x152, 0, 0x17D, 0,
                                   0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122, 0x161, 0x203A, 0x153, 0, 0x17E, 0x178};
/* o F0 da MacRoman (logotipo) vira espaço: o mOS não desenha marcas da Apple */
static const u16 macroman_hi[128] = {
    0xC4, 0xC5, 0xC7, 0xC9, 0xD1, 0xD6, 0xDC, 0xE1, 0xE0, 0xE2, 0xE4, 0xE3, 0xE5, 0xE7, 0xE9, 0xE8, 0xEA, 0xEB, 0xED, 0xEC, 0xEE, 0xEF,
    0xF1, 0xF3, 0xF2, 0xF4, 0xF6, 0xF5, 0xFA, 0xF9, 0xFB, 0xFC, 0x2020, 0xB0, 0xA2, 0xA3, 0xA7, 0x2022, 0xB6, 0xDF, 0xAE, 0xA9, 0x2122,
    0xB4, 0xA8, 0x2260, 0xC6, 0xD8, 0x221E, 0xB1, 0x2264, 0x2265, 0xA5, 0xB5, 0x2202, 0x2211, 0x220F, 0x3C0, 0x222B, 0xAA, 0xBA, 0x3A9,
    0xE6, 0xF8, 0xBF, 0xA1, 0xAC, 0x221A, 0x192, 0x2248, 0x2206, 0xAB, 0xBB, 0x2026, 0xA0, 0xC0, 0xC3, 0xD5, 0x152, 0x153, 0x2013, 0x2014,
    0x201C, 0x201D, 0x2018, 0x2019, 0xF7, 0x25CA, 0xFF, 0x178, 0x2044, 0x20AC, 0x2039, 0x203A, 0xFB01, 0xFB02, 0x2021, 0xB7, 0x201A,
    0x201E, 0x2030, 0xC2, 0xCA, 0xC1, 0xCB, 0xC8, 0xCD, 0xCE, 0xCF, 0xCC, 0xD3, 0xD4, 0x20, 0xD2, 0xDA, 0xDB, 0xD9, 0x131, 0x2C6, 0x2DC,
    0xAF, 0x2D8, 0x2D9, 0x2DA, 0xB8, 0x2DD, 0x2DB, 0x2C7};

static u32 glyph_name_unicode(const char *n) {
    if (!n || !n[0]) return 0;
    for (int i = 0; i < 95; i++) if (!strcmp(n, ascii_names[i])) return 32 + i;
    for (int i = 0; i < 96; i++) if (!strcmp(n, latin1_names[i])) return 0xA0 + i;
    for (u32 i = 0; i < ARRAY_LEN(extra_names); i++) if (!strcmp(n, extra_names[i].n)) return extra_names[i].u;
    if (!strncmp(n, "uni", 3) && strlen(n) >= 7) return (u32)strtol((char[5]){n[3], n[4], n[5], n[6], 0}, NULL, 16);
    if (n[0] == 'u' && strlen(n) >= 5 && strlen(n) <= 7) { char *e; long v = strtol(n + 1, &e, 16); if (!*e) return (u32)v; }
    /* nomes com sufixo (".sc", ".alt", "_"): a parte antes do ponto */
    const char *dot = strchr(n, '.');
    if (dot && dot > n && dot - n < 31) { char b[32]; memcpy(b, n, (usize)(dot - n)); b[dot - n] = 0; return glyph_name_unicode(b); }
    return 0;
}

enum { ENC_STD, ENC_WIN, ENC_MAC, ENC_IDENTITY };
typedef struct {
    pdf_obj *dict;               /* chave do cache */
    bool cid;                    /* Type0: códigos de 2 bytes */
    bool bold, mono;
    u32 *uni;                    /* código → Unicode (256 ou 65536 entradas); 0 = desconhecido */
    int ncodes;
    float *wid;                  /* larguras em milésimos de em, por código (ncodes); <0 = não informada */
    float dw;                    /* largura padrão */
    int firstc;
} pfont_t;

static u32 hex_u32(const u8 *s, u32 n) { u32 v = 0; for (u32 i = 0; i < n && i < 8; i++) v = v << 8 | s[i]; return v; }

static void parse_tounicode(pdf_doc *doc, pdf_obj *st, pfont_t *f) {
    usize n;
    const u8 *d = pdf_stream_data(doc, st, &n, NULL);
    if (!d || !n) return;
    void *tmp = NULL;
    pdf_lexer *L = pdf_lex_begin(doc, d, n);
    if (!L) return;
    pdf_obj *ops[3];
    int mode = 0;   /* 1 bfchar, 2 bfrange */
    int k = 0;
    for (pdf_obj *o; (o = pdfk_lex_next(L, &tmp));) {
        if (o->type == PO_OP) {
            const char *w = o->v.name;
            if (!strcmp(w, "beginbfchar")) mode = 1;
            else if (!strcmp(w, "beginbfrange")) mode = 2;
            else if (!strcmp(w, "endbfchar") || !strcmp(w, "endbfrange")) mode = 0;
            k = 0;
            continue;
        }
        if (!mode) continue;
        ops[k++] = o;
        if (mode == 1 && k == 2) {
            if (ops[0]->type == PO_STRING && ops[1]->type == PO_STRING && ops[1]->n >= 1) {
                u32 code = hex_u32(ops[0]->v.str, ops[0]->n);
                u32 u = ops[1]->n >= 2 ? (u32)(ops[1]->v.str[0] << 8 | ops[1]->v.str[1]) : ops[1]->v.str[0];
                if (ops[1]->n >= 4 && u >= 0xD800 && u < 0xDC00) u = 0x10000 + ((u - 0xD800) << 10) + ((ops[1]->v.str[2] << 8 | ops[1]->v.str[3]) - 0xDC00);
                if ((int)code < f->ncodes) f->uni[code] = u;
            }
            k = 0;
        } else if (mode == 2 && k == 3) {
            if (ops[0]->type == PO_STRING && ops[1]->type == PO_STRING) {
                u32 lo = hex_u32(ops[0]->v.str, ops[0]->n), hi = hex_u32(ops[1]->v.str, ops[1]->n);
                if (hi >= (u32)f->ncodes) hi = (u32)f->ncodes - 1;
                if (ops[2]->type == PO_STRING && ops[2]->n >= 1) {
                    u32 u = ops[2]->n >= 2 ? (u32)(ops[2]->v.str[ops[2]->n - 2] << 8 | ops[2]->v.str[ops[2]->n - 1]) : ops[2]->v.str[0];
                    u32 base = ops[2]->n >= 4 ? (u32)(ops[2]->v.str[0] << 8 | ops[2]->v.str[1]) : 0;
                    for (u32 c = lo; c <= hi && c - lo < 65536; c++) {
                        u32 v = u + (c - lo);
                        if (base >= 0xD800 && base < 0xDC00) v = 0x10000 + ((base - 0xD800) << 10) + (v - 0xDC00);
                        f->uni[c] = v;
                    }
                } else if (ops[2]->type == PO_ARRAY) {
                    for (u32 c = lo; c <= hi && c - lo < ops[2]->n; c++) {
                        pdf_obj *s = ops[2]->v.arr[c - lo];
                        if (s && s->type == PO_STRING && s->n >= 2) f->uni[c] = (u32)(s->v.str[0] << 8 | s->v.str[1]);
                    }
                }
            }
            k = 0;
        }
        if (k >= 3) k = 0;
    }
    pdf_lex_end(L);
    pdfk_tmp_free(tmp);
}

static void font_free(pfont_t *f) { kfree(f->uni); kfree(f->wid); memset(f, 0, sizeof *f); }

static void font_load(pdf_doc *doc, pdf_obj *fd, pfont_t *f) {
    memset(f, 0, sizeof *f);
    f->dict = fd;
    const char *sub = pdf_name(pdf_dict_get(doc, fd, "Subtype"));
    const char *bf = pdf_name(pdf_dict_get(doc, fd, "BaseFont"));
    f->cid = sub && !strcmp(sub, "Type0");
    if (bf) {
        f->bold = strstr(bf, "Bold") || strstr(bf, "bold") || strstr(bf, "Black") || strstr(bf, "Heavy") || strstr(bf, "Semibold");
        f->mono = strstr(bf, "Courier") || strstr(bf, "Mono") || strstr(bf, "mono");
    }
    f->ncodes = f->cid ? 65536 : 256;
    f->uni = kcalloc((usize)f->ncodes, sizeof(u32));
    f->wid = kmalloc((usize)f->ncodes * sizeof(float));
    if (!f->uni || !f->wid) { font_free(f); return; }
    for (int i = 0; i < f->ncodes; i++) f->wid[i] = -1;
    if (f->cid) {
        pdf_obj *dfa = pdf_dict_get(doc, fd, "DescendantFonts");
        pdf_obj *df = dfa ? pdf_array_get(doc, dfa, 0) : NULL;
        double v;
        f->dw = 1000;
        if (df && pdf_num(pdf_dict_get(doc, df, "DW"), &v)) f->dw = (float)v;
        pdf_obj *W = df ? pdf_dict_get(doc, df, "W") : NULL;
        /* /W [c [w1 w2 ...] c1 c2 w ...] */
        for (u32 i = 0; W && W->type == PO_ARRAY && i < W->n;) {
            double c0;
            if (!pdf_num(pdf_resolve(doc, W->v.arr[i]), &c0)) break;
            pdf_obj *nx = i + 1 < W->n ? pdf_resolve(doc, W->v.arr[i + 1]) : NULL;
            if (nx && nx->type == PO_ARRAY) {
                for (u32 j = 0; j < nx->n; j++) { double w; int c = (int)c0 + (int)j; if (c < 65536 && pdf_num(pdf_resolve(doc, nx->v.arr[j]), &w)) f->wid[c] = (float)w; }
                i += 2;
            } else {
                double c1, w;
                if (i + 2 >= W->n || !pdf_num(nx, &c1) || !pdf_num(pdf_resolve(doc, W->v.arr[i + 2]), &w)) break;
                for (int c = (int)c0; c <= (int)c1 && c < 65536; c++) f->wid[c] = (float)w;
                i += 3;
            }
        }
        /* Identity: sem ToUnicode, o código fica como Unicode (é o melhor palpite e acerta em muitos geradores) */
        for (int c = 0; c < 65536; c++) f->uni[c] = (u32)c;
    } else {
        double fc = 0;
        pdf_num(pdf_dict_get(doc, fd, "FirstChar"), &fc);
        f->firstc = (int)fc;
        pdf_obj *W = pdf_dict_get(doc, fd, "Widths");
        for (u32 i = 0; W && W->type == PO_ARRAY && i < W->n; i++) { double w; int c = f->firstc + (int)i; if (c >= 0 && c < 256 && pdf_num(pdf_resolve(doc, W->v.arr[i]), &w)) f->wid[c] = (float)w; }
        pdf_obj *fdesc = pdf_dict_get(doc, fd, "FontDescriptor");
        double mw;
        f->dw = fdesc && pdf_num(pdf_dict_get(doc, fdesc, "MissingWidth"), &mw) && mw > 0 ? (float)mw : -1;
        if (fdesc) {
            double flags = 0;
            pdf_num(pdf_dict_get(doc, fdesc, "Flags"), &flags);
            if ((int)flags & 1) f->mono = true;
            if ((int)flags & (1 << 18)) f->bold = true;
        }
        /* codificação base + /Differences */
        int enc = ENC_STD;
        const char *bn = bf ? bf : "";
        bool symbolic = strstr(bn, "Symbol") || strstr(bn, "Dingbats");
        if (!symbolic) enc = ENC_WIN;   /* fontes sem /Encoding: quase sempre texto latino (padrão do gerador) */
        pdf_obj *e = pdf_dict_get(doc, fd, "Encoding");
        const char *en = pdf_name(e);
        if (e && e->type == PO_DICT) en = pdf_name(pdf_dict_get(doc, e, "BaseEncoding"));
        if (en && !strcmp(en, "MacRomanEncoding")) enc = ENC_MAC;
        else if (en && !strcmp(en, "WinAnsiEncoding")) enc = ENC_WIN;
        else if (en && !strcmp(en, "StandardEncoding")) enc = ENC_STD;
        for (int c = 0; c < 256; c++) {
            u32 u = c;
            if (c >= 128) {
                if (enc == ENC_MAC) u = macroman_hi[c - 128];
                else if (enc == ENC_WIN && c < 160) u = winansi_hi[c - 128];
                else if (enc == ENC_STD) u = 0;
            } else if (enc == ENC_STD && c == 0x27) u = 0x2019;
            else if (enc == ENC_STD && c == 0x60) u = 0x2018;
            if (c < 32 && !symbolic) u = 0;
            f->uni[c] = u;
        }
        pdf_obj *dif = e && e->type == PO_DICT ? pdf_dict_get(doc, e, "Differences") : NULL;
        int code = 0;
        for (u32 i = 0; dif && dif->type == PO_ARRAY && i < dif->n; i++) {
            pdf_obj *o = pdf_resolve(doc, dif->v.arr[i]);
            double v;
            if (pdf_num(o, &v)) { code = (int)v; continue; }
            const char *gn = pdf_name(o);
            if (gn && code >= 0 && code < 256) { u32 u = glyph_name_unicode(gn); if (u) f->uni[code] = u; }
            code++;
        }
    }
    pdf_obj *tu = pdf_dict_get(doc, fd, "ToUnicode");
    if (tu && tu->type == PO_STREAM) parse_tounicode(doc, tu, f);
}

/* ================================================================ interpretador de conteúdo */
#define MAXFONTS 48
#define GSTACK 32
typedef struct {
    mtx_t ctm;
    u32 fill, stroke;
    pdf_obj *fill_cs, *stroke_cs;
    double lw;
    rect_t clip;
    double tc, tw, th, tl, tfs, trise;
    int tmode;
    pfont_t *font;
} gs_t;

typedef struct {
    pdf_doc *doc;
    surface_t *s;            /* NULL: só extrai o texto */
    sbuf_t *text;
    gs_t g, stack[GSTACK];
    int sp;
    mtx_t tm, tlm;
    path_t path;
    double cx, cy;           /* ponto atual (espaço do usuário) */
    int pending_clip;        /* 1 W, 2 W* */
    pfont_t fonts[MAXFONTS];
    int nfonts;
    int depth;
    long budget;             /* limite de operadores por página (conteúdo malformado não trava o desktop) */
    double last_tx, last_ty, last_size;  /* posição do último caractere, para espaços e quebras no texto extraído */
    bool have_last;
} rc_t;

static u32 rgb_d(double r, double g, double b) {
    int R = (int)(CLAMP(r, 0, 1) * 255 + 0.5), G = (int)(CLAMP(g, 0, 1) * 255 + 0.5), B = (int)(CLAMP(b, 0, 1) * 255 + 0.5);
    return RGB(R, G, B);
}
static u32 cmyk_d(double c, double m, double y, double k) { return rgb_d((1 - c) * (1 - k), (1 - m) * (1 - k), (1 - y) * (1 - k)); }

static int cs_ncomp(pdf_doc *doc, pdf_obj *cs) {
    cs = pdf_resolve(doc, cs);
    const char *n = pdf_name(cs);
    if (cs && cs->type == PO_ARRAY && cs->n) n = pdf_name(pdf_resolve(doc, cs->v.arr[0]));
    if (!n) return 3;
    if (!strcmp(n, "DeviceGray") || !strcmp(n, "G") || !strcmp(n, "CalGray") || !strcmp(n, "Indexed") || !strcmp(n, "I") || !strcmp(n, "Separation")) return 1;
    if (!strcmp(n, "DeviceCMYK") || !strcmp(n, "CMYK")) return 4;
    if (!strcmp(n, "ICCBased") && cs->type == PO_ARRAY && cs->n > 1) {
        double N = 3;
        pdf_num(pdf_dict_get(doc, pdf_resolve(doc, cs->v.arr[1]), "N"), &N);
        return (int)N;
    }
    return 3;
}

/* cor a partir de n componentes no espaço cs (Indexed procura na tabela) */
static u32 color_from(rc_t *R, pdf_obj *cs, const double *v, int n) {
    pdf_doc *doc = R->doc;
    cs = pdf_resolve(doc, cs);
    if (cs && cs->type == PO_ARRAY && cs->n >= 4) {
        const char *k = pdf_name(pdf_resolve(doc, cs->v.arr[0]));
        if (k && (!strcmp(k, "Indexed") || !strcmp(k, "I")) && n >= 1) {
            pdf_obj *base = pdf_resolve(doc, cs->v.arr[1]), *lk = pdf_resolve(doc, cs->v.arr[3]);
            int nb = cs_ncomp(doc, base), idx = (int)v[0];
            const u8 *tb = NULL;
            usize tl = 0;
            if (lk && lk->type == PO_STRING) { tb = lk->v.str; tl = lk->n; }
            else if (lk && lk->type == PO_STREAM) tb = pdf_stream_data(doc, lk, &tl, NULL);
            if (tb && (usize)(idx + 1) * nb <= tl) {
                double c[4];
                for (int i = 0; i < nb && i < 4; i++) c[i] = tb[idx * nb + i] / 255.0;
                return color_from(R, base, c, nb);
            }
            return RGB(0, 0, 0);
        }
        if (k && !strcmp(k, "Separation") && n >= 1) { double t = 1 - v[0]; return rgb_d(t, t, t); }   /* tinta: aproximação em cinza */
    }
    if (n == 1) return rgb_d(v[0], v[0], v[0]);
    if (n == 4) return cmyk_d(v[0], v[1], v[2], v[3]);
    if (n >= 3) return rgb_d(v[0], v[1], v[2]);
    return RGB(0, 0, 0);
}

static pdf_obj *res_get(rc_t *R, pdf_obj *res, const char *cat, const char *name) {
    pdf_obj *d = pdf_dict_get(R->doc, res, cat);
    return d ? pdf_dict_get(R->doc, d, name) : NULL;
}

static pfont_t *font_for(rc_t *R, pdf_obj *fd) {
    if (!fd) return NULL;
    for (int i = 0; i < R->nfonts; i++) if (R->fonts[i].dict == fd) return &R->fonts[i];
    if (R->nfonts == MAXFONTS) { font_free(&R->fonts[0]); memmove(R->fonts, R->fonts + 1, sizeof(pfont_t) * (MAXFONTS - 1)); R->nfonts--; }
    pfont_t *f = &R->fonts[R->nfonts];
    font_load(R->doc, fd, f);
    if (!f->uni) return NULL;
    R->nfonts++;
    return f;
}

/* pontos do caminho: o ponto do usuário vai para pixels pela CTM no momento da construção */
static void up(rc_t *R, double x, double y, float *ox, float *oy) { double a, b; mt_apply(&R->g.ctm, x, y, &a, &b); *ox = (float)a; *oy = (float)b; }
static void p_move(rc_t *R, double x, double y) { float a, b; up(R, x, y, &a, &b); path_move(&R->path, a, b); R->cx = x; R->cy = y; }
static void p_line(rc_t *R, double x, double y) {
    if (!R->path.nsub) p_move(R, R->cx, R->cy);
    float a, b; up(R, x, y, &a, &b); path_pt(&R->path, a, b); R->cx = x; R->cy = y;
}
static void p_curve(rc_t *R, double x1, double y1, double x2, double y2, double x3, double y3) {
    if (!R->path.nsub) p_move(R, R->cx, R->cy);
    float ax, ay, bx, by, cx, cy, dx, dy;
    up(R, R->cx, R->cy, &ax, &ay); up(R, x1, y1, &bx, &by); up(R, x2, y2, &cx, &cy); up(R, x3, y3, &dx, &dy);
    float len = kit_fabs(bx - ax) + kit_fabs(by - ay) + kit_fabs(cx - bx) + kit_fabs(cy - by) + kit_fabs(dx - cx) + kit_fabs(dy - cy);
    int n = CLAMP((int)(len / 4), 2, 48);
    for (int i = 1; i <= n; i++) {
        float t = (float)i / n, u = 1 - t;
        float px = u * u * u * ax + 3 * u * u * t * bx + 3 * u * t * t * cx + t * t * t * dx;
        float py = u * u * u * ay + 3 * u * u * t * by + 3 * u * t * t * cy + t * t * t * dy;
        path_pt(&R->path, px, py);
    }
    R->cx = x3; R->cy = y3;
}
static void p_close(rc_t *R) {
    if (!R->path.nsub) return;
    int a = R->path.sub[R->path.nsub - 1];
    path_pt(&R->path, R->path.xy[a * 2], R->path.xy[a * 2 + 1]);
}

static void stroke_path(rc_t *R) {
    if (!R->s) return;
    double w = R->g.lw * mt_scale(&R->g.ctm);
    if (w < 1) w = 1;
    rect_t pc = surface_push_clip(R->s, R->g.clip);
    path_t *p = &R->path;
    for (int k = 0; k < p->nsub; k++) {
        int a = p->sub[k], b = k + 1 < p->nsub ? p->sub[k + 1] : p->n;
        for (int i = a; i + 1 < b; i++) gfx_line(R->s, p->xy[i * 2], p->xy[i * 2 + 1], p->xy[i * 2 + 2], p->xy[i * 2 + 3], (float)w, R->g.stroke);
    }
    surface_pop_clip(R->s, pc);
}
static void end_path(rc_t *R) {
    if (R->pending_clip && R->path.n) {
        float x0, y0, x1, y1;
        path_bbox(&R->path, &x0, &y0, &x1, &y1);
        rect_t r = rect_make((int)x0, (int)y0, (int)(x1 - x0 + 1.999f), (int)(y1 - y0 + 1.999f));
        R->g.clip = rect_intersect(R->g.clip, r);
    }
    R->pending_clip = 0;
    path_reset(&R->path);
}

/* ---------------------------------------------------------------- imagens */
static void draw_image_surface(rc_t *R, surface_t *img, const u8 *alpha) {
    if (!R->s || !img) return;
    /* a imagem ocupa o quadrado unitário do espaço do usuário: (0,0) embaixo à esquerda = última linha */
    mtx_t inv;
    if (!mt_invert(&R->g.ctm, &inv)) return;
    double xs[4], ys[4];
    mt_apply(&R->g.ctm, 0, 0, &xs[0], &ys[0]); mt_apply(&R->g.ctm, 1, 0, &xs[1], &ys[1]);
    mt_apply(&R->g.ctm, 0, 1, &xs[2], &ys[2]); mt_apply(&R->g.ctm, 1, 1, &xs[3], &ys[3]);
    double mnx = xs[0], mxx = xs[0], mny = ys[0], mxy = ys[0];
    for (int i = 1; i < 4; i++) { if (xs[i] < mnx) mnx = xs[i]; if (xs[i] > mxx) mxx = xs[i]; if (ys[i] < mny) mny = ys[i]; if (ys[i] > mxy) mxy = ys[i]; }
    rect_t r = rect_intersect(rect_intersect(R->g.clip, rect_make(0, 0, R->s->w, R->s->h)), rect_make((int)mnx, (int)mny, (int)(mxx - mnx) + 2, (int)(mxy - mny) + 2));
    if (rect_empty(r)) return;
    /* caso comum (sem giro): escala direta */
    bool axis = kit_fabs(R->g.ctm.b) < 1e-9 && kit_fabs(R->g.ctm.c) < 1e-9;
    for (int y = r.y; y < r.y + r.h; y++) {
        u32 *row = R->s->px + (usize)y * R->s->stride;
        for (int x = r.x; x < r.x + r.w; x++) {
            double u, v;
            if (axis) { u = (x + 0.5 - R->g.ctm.e) / R->g.ctm.a; v = (y + 0.5 - R->g.ctm.f) / R->g.ctm.d; }
            else mt_apply(&inv, x + 0.5, y + 0.5, &u, &v);
            if (u < 0 || u >= 1 || v < 0 || v >= 1) continue;
            int ix = (int)(u * img->w), iy = (int)((1 - v) * img->h);
            if (ix >= img->w) ix = img->w - 1;
            if (iy >= img->h) iy = img->h - 1;
            u32 c = img->px[(usize)iy * img->stride + ix];
            int a = alpha ? alpha[(usize)iy * img->w + ix] : 255;
            if (a >= 255) row[x] = c | 0xFF000000u;
            else if (a > 0) gfx_pixel(R->s, x, y, c | 0xFF000000u, a);
        }
    }
}

/* amostras cruas → superfície RGB. bpc 1/2/4/8/16; decode invertido em [1 0] */
static surface_t *raw_image(rc_t *R, pdf_obj *dict, const u8 *d, usize n, int w, int h, int bpc, pdf_obj *cs, bool mask, u32 mask_color, u8 **alpha_out) {
    pdf_doc *doc = R->doc;
    int nc = mask ? 1 : cs_ncomp(doc, cs);
    if (w <= 0 || h <= 0 || w > 12000 || h > 12000 || nc < 1 || nc > 4) return NULL;
    if (bpc != 1 && bpc != 2 && bpc != 4 && bpc != 8 && bpc != 16) return NULL;
    usize rowbytes = ((usize)w * nc * bpc + 7) / 8;
    if (rowbytes * h > n) h = (int)(n / rowbytes);
    if (h <= 0) return NULL;
    pdf_obj *dec = pdf_dict_get(doc, dict, "Decode");
    if (!dec) dec = pdf_dict_get(doc, dict, "D");
    bool inv = false;
    if (dec && dec->type == PO_ARRAY && dec->n >= 2) { double a, b; if (pdf_num(pdf_resolve(doc, dec->v.arr[0]), &a) && pdf_num(pdf_resolve(doc, dec->v.arr[1]), &b)) inv = a > b; }
    bool indexed = false;
    pdf_obj *csr = pdf_resolve(doc, cs);
    if (csr && csr->type == PO_ARRAY && csr->n) { const char *k = pdf_name(pdf_resolve(doc, csr->v.arr[0])); indexed = k && (!strcmp(k, "Indexed") || !strcmp(k, "I")); }
    surface_t *o = surface_new(w, h);
    if (!o) return NULL;
    u8 *alpha = mask ? kmalloc((usize)w * h) : NULL;
    int maxv = (1 << (bpc > 8 ? 8 : bpc)) - 1;
    u32 pal[256];
    if (indexed && bpc <= 8) for (int i = 0; i <= maxv; i++) { double v = i; pal[i] = color_from(R, csr, &v, 1); }
    for (int y = 0; y < h; y++) {
        const u8 *row = d + (usize)y * rowbytes;
        for (int x = 0; x < w; x++) {
            int comp[4];
            for (int c = 0; c < nc; c++) {
                usize bit = ((usize)x * nc + c) * bpc;
                int v;
                if (bpc == 8) v = row[bit / 8];
                else if (bpc == 16) v = row[bit / 8];
                else v = (row[bit / 8] >> (8 - bpc - (int)(bit % 8))) & maxv;
                if (inv) v = maxv - v;
                comp[c] = v;
            }
            u32 px;
            if (mask) {
                /* máscara de estêncil: amostra 0 pinta (com Decode [1 0], 1 pinta) */
                alpha[(usize)y * w + x] = comp[0] == 0 ? 255 : 0;
                px = mask_color;
            } else if (indexed) px = pal[comp[0] & 255];
            else {
                int sc = bpc == 16 ? 255 : maxv;
                if (nc == 1) { int g = comp[0] * 255 / sc; px = RGB(g, g, g); }
                else if (nc == 3) px = RGB(comp[0] * 255 / sc, comp[1] * 255 / sc, comp[2] * 255 / sc);
                else if (nc == 4) px = cmyk_d(comp[0] / (double)sc, comp[1] / (double)sc, comp[2] / (double)sc, comp[3] / (double)sc);
                else px = RGB(0, 0, 0);
            }
            o->px[(usize)y * o->stride + x] = px | 0xFF000000u;
        }
    }
    *alpha_out = alpha;
    return o;
}

static surface_t *decode_image(rc_t *R, pdf_obj *st, u8 **alpha) {
    pdf_doc *doc = R->doc;
    *alpha = NULL;
    double w = 0, h = 0, bpc = 8;
    if (!pdf_num(pdf_dict_get(doc, st, "Width"), &w)) pdf_num(pdf_dict_get(doc, st, "W"), &w);
    if (!pdf_num(pdf_dict_get(doc, st, "Height"), &h)) pdf_num(pdf_dict_get(doc, st, "H"), &h);
    if (!pdf_num(pdf_dict_get(doc, st, "BitsPerComponent"), &bpc)) pdf_num(pdf_dict_get(doc, st, "BPC"), &bpc);
    pdf_obj *im = pdf_dict_get(doc, st, "ImageMask");
    if (!im) im = pdf_dict_get(doc, st, "IM");
    bool mask = im && im->type == PO_BOOL && im->v.b;
    if (mask) bpc = 1;
    pdf_obj *cs = pdf_dict_get(doc, st, "ColorSpace");
    if (!cs) cs = pdf_dict_get(doc, st, "CS");
    const char *csn = pdf_name(cs);
    if (csn && R->depth >= 0) { /* nome de recurso (só em imagem inline): fica como está, cs_ncomp cai em RGB */ }
    usize n;
    const char *imgf = NULL;
    const u8 *d = pdf_stream_data(doc, st, &n, &imgf);
    if (!d) return NULL;
    surface_t *s = NULL;
    if (imgf) {
        if (!strcmp(imgf, "DCTDecode") || !strcmp(imgf, "DCT")) s = image_decode(d, n);
        if (!s) return NULL;   /* JPX, JBIG2, CCITT: sem decodificador no kernel */
    } else s = raw_image(R, st, d, n, (int)w, (int)h, (int)bpc, cs, mask, R->g.fill, alpha);
    if (!s) return NULL;
    /* SMask: canal alfa em cinza do mesmo tamanho */
    pdf_obj *sm = pdf_dict_get(doc, st, "SMask");
    if (sm && sm->type == PO_STREAM && !*alpha) {
        double sw = 0, sh = 0, sb = 8;
        pdf_num(pdf_dict_get(doc, sm, "Width"), &sw); pdf_num(pdf_dict_get(doc, sm, "Height"), &sh); pdf_num(pdf_dict_get(doc, sm, "BitsPerComponent"), &sb);
        usize mn;
        const char *mf = NULL;
        const u8 *md = pdf_stream_data(doc, sm, &mn, &mf);
        if (md && !mf && (int)sw == s->w && (int)sh == s->h && sb == 8 && mn >= (usize)s->w * s->h) {
            u8 *a = kmalloc((usize)s->w * s->h);
            if (a) { memcpy(a, md, (usize)s->w * s->h); *alpha = a; }
        }
    }
    return s;
}

static void do_image(rc_t *R, pdf_obj *st) {
    if (!R->s) return;
    u8 *alpha = NULL;
    surface_t *img = decode_image(R, st, &alpha);
    if (!img) return;
    draw_image_surface(R, img, alpha);
    surface_free(img);
    kfree(alpha);
}

/* ---------------------------------------------------------------- texto */
static void text_char(rc_t *R, u32 code, int nbytes) {
    pfont_t *f = R->g.font;
    double w0;
    u32 uc = f && (int)code < f->ncodes ? f->uni[code] : code;
    font_t *sysf = font_get(f && f->bold ? FONT_BOLD : FONT_REGULAR);
    char utf[8];
    int ul = 0;
    if (uc >= 32 && uc != 0xFFFD) ul = utf8_encode(uc, utf);
    utf[ul] = 0;
    if (f && (int)code < f->ncodes && f->wid[code] >= 0) w0 = f->wid[code];
    else if (f && f->dw >= 0 && f->cid) w0 = f->dw;
    else if (ul) w0 = text_width(sysf, 100, utf) * 10.0;   /* sem larguras no PDF (fontes padrão): as da fonte do sistema */
    else w0 = f && f->dw > 0 ? f->dw : 500;
    mtx_t trm = mt_mul(R->tm, R->g.ctm);
    double gx, gy;
    mt_apply(&trm, 0, R->g.trise, &gx, &gy);
    double size = R->g.tfs * kit_sqrt(trm.c * trm.c + trm.d * trm.d);
    if (ul && uc != ' ' && uc != 0xA0) {
        if (R->s && R->g.tmode != 3 && R->g.tmode != 7 && size >= 0.6) {
            u32 col = (R->g.tmode == 1 || R->g.tmode == 5) ? R->g.stroke : R->g.fill;
            rect_t pc = surface_push_clip(R->s, R->g.clip);
            float sz = (float)size;
            /* largura que o PDF reserva × a do sistema: uma letra larga demais é comprimida para não invadir a vizinha */
            double want = w0 / 1000.0 * R->g.tfs * R->g.th * kit_sqrt(trm.a * trm.a + trm.b * trm.b);
            int have = text_width(sysf, sz, utf);
            if (have > 0 && want > 0.5 && have > want * 1.25) sz = (float)(sz * want * 1.25 / have);
            if (f && f->mono) mono_draw(R->s, sz, (int)gx, (int)(gy + 0.5), col, utf, 1);
            else text_draw(R->s, sysf, sz, (int)(gx + 0.5), (int)(gy + 0.5), col, utf);
            surface_pop_clip(R->s, pc);
        }
        if (R->text) {
            if (R->have_last) {
                double dy = gy - R->last_ty, dx = gx - R->last_tx;
                if (kit_fabs(dy) > R->last_size * 0.6) sb_putc(R->text, '\n');
                else if (dx > R->last_size * 0.25) sb_putc(R->text, ' ');
            }
            sb_puts(R->text, utf);
            R->have_last = true;
            R->last_size = size > 1 ? size : 1;
        }
    }
    double adv = (w0 / 1000.0 * R->g.tfs + R->g.tc + (nbytes == 1 && code == 32 ? R->g.tw : 0)) * R->g.th;
    mtx_t t = {1, 0, 0, 1, adv, 0};
    R->tm = mt_mul(t, R->tm);
    if (R->text && ul) { mtx_t trm2 = mt_mul(R->tm, R->g.ctm); mt_apply(&trm2, 0, R->g.trise, &R->last_tx, &R->last_ty); }
}
static void show_string(rc_t *R, pdf_obj *s) {
    if (!s || s->type != PO_STRING) return;
    bool two = R->g.font && R->g.font->cid;
    for (u32 i = 0; i < s->n;) {
        if (two && i + 1 < s->n) { text_char(R, (u32)s->v.str[i] << 8 | s->v.str[i + 1], 2); i += 2; }
        else { text_char(R, s->v.str[i], 1); i++; }
    }
}
static void text_newline(rc_t *R, double tx, double ty) {
    mtx_t t = {1, 0, 0, 1, tx, ty};
    R->tlm = mt_mul(t, R->tlm);
    R->tm = R->tlm;
}

/* ---------------------------------------------------------------- laço de operadores */
#define MAXOPS 48
static void run_content(rc_t *R, const u8 *data, usize len, pdf_obj *res);

static void do_xobject(rc_t *R, pdf_obj *res, const char *name) {
    pdf_obj *x = res_get(R, res, "XObject", name);
    if (!x || x->type != PO_STREAM) return;
    const char *st = pdf_name(pdf_dict_get(R->doc, x, "Subtype"));
    if (st && !strcmp(st, "Image")) { do_image(R, x); return; }
    if (!st || strcmp(st, "Form") || R->depth >= 8) return;
    pdf_obj *m = pdf_dict_get(R->doc, x, "Matrix");
    gs_t save = R->g;
    if (m && m->type == PO_ARRAY && m->n >= 6) {
        double v[6];
        for (int i = 0; i < 6; i++) if (!pdf_num(pdf_resolve(R->doc, m->v.arr[i]), &v[i])) v[i] = (i == 0 || i == 3);
        mtx_t M = {v[0], v[1], v[2], v[3], v[4], v[5]};
        R->g.ctm = mt_mul(M, R->g.ctm);
    }
    pdf_obj *fr = pdf_dict_get(R->doc, x, "Resources");
    usize n;
    const u8 *d = pdf_stream_data(R->doc, x, &n, NULL);
    mtx_t tm = R->tm, tlm = R->tlm;
    if (d) { R->depth++; run_content(R, d, n, fr ? fr : res); R->depth--; }
    R->g = save;
    R->tm = tm; R->tlm = tlm;
}

static void run_content(rc_t *R, const u8 *data, usize len, pdf_obj *res) {
    pdf_doc *doc = R->doc;
    void *tmp = NULL;
    pdf_lexer *L = pdf_lex_begin(doc, data, len);
    if (!L) return;
    pdf_obj *op[MAXOPS];
    int no = 0;
    double v[8];
    for (pdf_obj *o; (o = pdfk_lex_next(L, &tmp));) {
        if (o->type != PO_OP) { if (no < MAXOPS) op[no++] = o; continue; }
        if (--R->budget < 0) break;
        const char *k = o->v.name;
        int nv = 0;
        for (int i = 0; i < no && nv < 8; i++) if (pdf_num(op[i], &v[nv])) nv++;
#define N(i) (nv > (i) ? v[i] : 0)
        switch (k[0]) {
        case 'q': if (!k[1] && R->sp < GSTACK) R->stack[R->sp++] = R->g; break;
        case 'Q': if (!k[1] && R->sp > 0) R->g = R->stack[--R->sp]; break;
        case 'c':
            if (!strcmp(k, "cm") && nv >= 6) { mtx_t M = {v[0], v[1], v[2], v[3], v[4], v[5]}; R->g.ctm = mt_mul(M, R->g.ctm); }
            else if (!k[1] && nv >= 6) p_curve(R, v[0], v[1], v[2], v[3], v[4], v[5]);
            else if (!strcmp(k, "cs") && no) { R->g.fill_cs = op[0]->type == PO_NAME ? (strcmp(op[0]->v.name, "DeviceGray") && strcmp(op[0]->v.name, "DeviceRGB") && strcmp(op[0]->v.name, "DeviceCMYK") ? res_get(R, res, "ColorSpace", op[0]->v.name) : op[0]) : NULL; if (!R->g.fill_cs) R->g.fill_cs = op[0]; R->g.fill = RGB(0, 0, 0); }
            break;
        case 'C': if (!strcmp(k, "CS") && no) { R->g.stroke_cs = op[0]->type == PO_NAME ? (strcmp(op[0]->v.name, "DeviceGray") && strcmp(op[0]->v.name, "DeviceRGB") && strcmp(op[0]->v.name, "DeviceCMYK") ? res_get(R, res, "ColorSpace", op[0]->v.name) : op[0]) : NULL; if (!R->g.stroke_cs) R->g.stroke_cs = op[0]; R->g.stroke = RGB(0, 0, 0); } break;
        case 'w': if (!k[1] && nv) R->g.lw = v[0]; break;
        case 'm': if (!k[1] && nv >= 2) p_move(R, v[0], v[1]); break;
        case 'l': if (!k[1] && nv >= 2) p_line(R, v[0], v[1]); break;
        case 'v': if (!k[1] && nv >= 4) p_curve(R, R->cx, R->cy, v[0], v[1], v[2], v[3]); break;
        case 'y': if (!k[1] && nv >= 4) p_curve(R, v[0], v[1], v[2], v[3], v[2], v[3]); break;
        case 'h': if (!k[1]) p_close(R); break;
        case 'r':
            if (!strcmp(k, "re") && nv >= 4) { p_move(R, v[0], v[1]); p_line(R, v[0] + v[2], v[1]); p_line(R, v[0] + v[2], v[1] + v[3]); p_line(R, v[0], v[1] + v[3]); p_close(R); R->cx = v[0]; R->cy = v[1]; }
            else if (!strcmp(k, "rg") && nv >= 3) { R->g.fill = rgb_d(v[0], v[1], v[2]); R->g.fill_cs = NULL; }
            break;
        case 'R': if (!strcmp(k, "RG") && nv >= 3) { R->g.stroke = rgb_d(v[0], v[1], v[2]); R->g.stroke_cs = NULL; } break;
        case 'g': if (!k[1] && nv) { R->g.fill = rgb_d(v[0], v[0], v[0]); R->g.fill_cs = NULL; } break;
        case 'G': if (!k[1] && nv) { R->g.stroke = rgb_d(v[0], v[0], v[0]); R->g.stroke_cs = NULL; } break;
        case 'k': if (!k[1] && nv >= 4) { R->g.fill = cmyk_d(v[0], v[1], v[2], v[3]); R->g.fill_cs = NULL; } break;
        case 'K': if (!k[1] && nv >= 4) { R->g.stroke = cmyk_d(v[0], v[1], v[2], v[3]); R->g.stroke_cs = NULL; } break;
        case 's':
            if (!strcmp(k, "sc") || !strcmp(k, "scn")) { if (nv && (no == nv)) R->g.fill = color_from(R, R->g.fill_cs, v, R->g.fill_cs ? MIN(nv, cs_ncomp(doc, R->g.fill_cs)) : nv); else if (!nv) R->g.fill = RGB(200, 200, 205); }
            else if (!k[1]) { p_close(R); if (R->s) stroke_path(R); end_path(R); }
            else if (!strcmp(k, "sh")) { /* sombreado: sem suporte; fica o fundo */ }
            break;
        case 'S':
            if (!strcmp(k, "SC") || !strcmp(k, "SCN")) { if (nv && no == nv) R->g.stroke = color_from(R, R->g.stroke_cs, v, R->g.stroke_cs ? MIN(nv, cs_ncomp(doc, R->g.stroke_cs)) : nv); }
            else if (!k[1]) { if (R->s) stroke_path(R); end_path(R); }
            break;
        case 'f': case 'F':
            if (!k[1] || (k[0] == 'f' && k[1] == '*' && !k[2])) { fill_path(R->s, &R->path, k[1] == '*', R->g.fill, R->g.clip); end_path(R); }
            break;
        case 'B':
            if (!k[1] || (k[1] == '*' && !k[2])) { fill_path(R->s, &R->path, k[1] == '*', R->g.fill, R->g.clip); stroke_path(R); end_path(R); }
            else if (!strcmp(k, "BT")) { R->tm = R->tlm = MTX_ID; }
            else if (!strcmp(k, "BI")) {
                pdf_obj *st = pdfk_lex_inline_image(L, &tmp);
                if (st && R->s) {
                    u8 *alpha = NULL;
                    surface_t *img = decode_image(R, st, &alpha);
                    if (img) { draw_image_surface(R, img, alpha); surface_free(img); }
                    kfree(alpha);
                }
            }
            break;
        case 'b':
            if (!k[1] || (k[1] == '*' && !k[2])) { p_close(R); fill_path(R->s, &R->path, k[1] == '*', R->g.fill, R->g.clip); stroke_path(R); end_path(R); }
            break;
        case 'n': if (!k[1]) end_path(R); break;
        case 'W': if (!k[1]) R->pending_clip = 1; else if (k[1] == '*' && !k[2]) R->pending_clip = 2; break;
        case 'T':
            switch (k[1]) {
            case 'f': if (no >= 1 && op[0]->type == PO_NAME) { R->g.font = font_for(R, res_get(R, res, "Font", op[0]->v.name)); if (nv) R->g.tfs = v[nv - 1]; } break;
            case 'c': if (nv) R->g.tc = v[0]; break;
            case 'w': if (nv) R->g.tw = v[0]; break;
            case 'z': if (nv) R->g.th = v[0] / 100.0; break;
            case 'L': if (nv) R->g.tl = v[0]; break;
            case 's': if (nv) R->g.trise = v[0]; break;
            case 'r': if (nv) R->g.tmode = (int)v[0]; break;
            case 'd': if (nv >= 2) text_newline(R, v[0], v[1]); break;
            case 'D': if (nv >= 2) { R->g.tl = -v[1]; text_newline(R, v[0], v[1]); } break;
            case 'm': if (nv >= 6) { mtx_t M = {v[0], v[1], v[2], v[3], v[4], v[5]}; R->tm = R->tlm = M; } break;
            case '*': text_newline(R, 0, -R->g.tl); break;
            case 'j': if (no) show_string(R, op[no - 1]); break;
            case 'J':
                if (no && op[no - 1]->type == PO_ARRAY) {
                    pdf_obj *a = op[no - 1];
                    for (u32 i = 0; i < a->n; i++) {
                        pdf_obj *e = a->v.arr[i];
                        double d;
                        if (e && e->type == PO_STRING) show_string(R, e);
                        else if (pdf_num(e, &d)) {
                            double adv = -d / 1000.0 * R->g.tfs * R->g.th;
                            mtx_t t = {1, 0, 0, 1, adv, 0};
                            R->tm = mt_mul(t, R->tm);
                            if (R->text && d < -250 && R->have_last) sb_putc(R->text, ' ');
                        }
                    }
                }
                break;
            }
            break;
        case '\'': text_newline(R, 0, -R->g.tl); if (no) show_string(R, op[no - 1]); break;
        case '"': if (nv >= 2) { R->g.tw = v[0]; R->g.tc = v[1]; } text_newline(R, 0, -R->g.tl); if (no) show_string(R, op[no - 1]); break;
        case 'D': if (!strcmp(k, "Do") && no && op[0]->type == PO_NAME) do_xobject(R, res, op[0]->v.name); break;
        case 'd':
            if (!strcmp(k, "d0") || !strcmp(k, "d1")) { /* Type3: largura do glifo, nada a desenhar aqui */ }
            break;
        default: break;
        }
#undef N
        no = 0;
    }
    pdf_lex_end(L);
    pdfk_tmp_free(tmp);
}

/* caixa da página (CropBox ou MediaBox) em pontos e giro */
static void page_box(pdf_doc *doc, pdf_obj *pg, double *x0, double *y0, double *x1, double *y1, int *rot) {
    *x0 = 0; *y0 = 0; *x1 = 612; *y1 = 792; *rot = 0;
    pdf_obj *b = pdf_page_attr(doc, pg, "CropBox");
    if (!b || b->type != PO_ARRAY || b->n < 4) b = pdf_page_attr(doc, pg, "MediaBox");
    if (b && b->type == PO_ARRAY && b->n >= 4) {
        double v[4];
        bool ok = true;
        for (int i = 0; i < 4; i++) ok &= pdf_num(pdf_resolve(doc, b->v.arr[i]), &v[i]) != 0;
        if (ok && v[2] != v[0] && v[3] != v[1]) { *x0 = MIN(v[0], v[2]); *x1 = MAX(v[0], v[2]); *y0 = MIN(v[1], v[3]); *y1 = MAX(v[1], v[3]); }
    }
    double r = 0;
    if (pdf_num(pdf_page_attr(doc, pg, "Rotate"), &r)) { int ri = ((int)r % 360 + 360) % 360; *rot = ri - ri % 90; }
}
/* tamanho exibido em pontos (com o giro) */
static void page_size(pdf_doc *doc, int idx, double *w, double *h) {
    double x0, y0, x1, y1;
    int rot;
    page_box(doc, pdf_page(doc, idx), &x0, &y0, &x1, &y1, &rot);
    *w = rot % 180 ? y1 - y0 : x1 - x0;
    *h = rot % 180 ? x1 - x0 : y1 - y0;
}

/* desenha a página idx em sc pixels por ponto; text recebe o texto (pode ser NULL); s NULL = só texto */
static surface_t *render_page(pdf_doc *doc, int idx, double sc, sbuf_t *text, bool draw) {
    pdf_obj *pg = pdf_page(doc, idx);
    if (!pg) return NULL;
    double x0, y0, x1, y1;
    int rot;
    page_box(doc, pg, &x0, &y0, &x1, &y1, &rot);
    double pw = rot % 180 ? y1 - y0 : x1 - x0, ph = rot % 180 ? x1 - x0 : y1 - y0;
    int W = MAX(1, (int)(pw * sc + 0.5)), H = MAX(1, (int)(ph * sc + 0.5));
    if (draw && ((i64)W * H > 40000000)) return NULL;
    surface_t *s = NULL;
    if (draw) { s = surface_new(W, H); if (!s) return NULL; gfx_fill(s, 0, 0, W, H, RGB(255, 255, 255)); }
    rc_t *R = kcalloc(1, sizeof(rc_t));
    if (!R) { if (s) surface_free(s); return NULL; }
    R->doc = doc; R->s = s; R->text = text;
    mtx_t base;
    switch (rot) {
    case 90: base = (mtx_t){0, sc, sc, 0, -y0 * sc, -x0 * sc}; break;
    case 180: base = (mtx_t){-sc, 0, 0, sc, x1 * sc, -y0 * sc}; break;
    case 270: base = (mtx_t){0, -sc, -sc, 0, y1 * sc, x1 * sc}; break;
    default: base = (mtx_t){sc, 0, 0, -sc, -x0 * sc, y1 * sc}; break;
    }
    R->g.ctm = base;
    R->g.lw = 1; R->g.th = 1;
    R->g.fill = R->g.stroke = RGB(0, 0, 0);
    R->g.clip = rect_make(0, 0, W, H);
    R->budget = 3000000;
    u8 *data;
    usize len;
    pdf_page_contents(doc, pg, &data, &len);
    if (data) {
        run_content(R, data, len, pdf_page_attr(doc, pg, "Resources"));
        kfree(data);
    }
    for (int i = 0; i < R->nfonts; i++) font_free(&R->fonts[i]);
    path_free(&R->path);
    kfree(R);
    return s;
}

/* ================================================================ janela */
#define CACHE 6
#define THUMBS 24
#define GAP 18
typedef struct {
    char path[300], name[120];
    pdf_doc *doc;
    int npages;
    double *pw, *ph;          /* tamanhos das páginas em pontos */
    double zoom;              /* pixels por ponto; 0 = ajustar à largura */
    double zoom_used;
    int scroll, scroll_x;
    int cur;                  /* página no topo da vista */
    struct { int page; int zkey; surface_t *s; u64 used; } cache[CACHE];
    struct { int page; surface_t *s; u64 used; } thumb[THUMBS];
    u64 clock;
    bool info;
    char **text;              /* texto de cada página (busca), extraído aos poucos */
    int text_done;
    char query[96], last_query[96];
    int hits, hit_page;
    bool searching;
    bool locked;
    char pass[64];
    int goto_page;
    char title[160], author[120], producer[120];
} pdfw_t;

static double eff_zoom(pdfw_t *v, int area_w) {
    if (v->zoom > 0) return v->zoom;
    double maxw = 1;
    for (int i = 0; i < v->npages && i < 64; i++) if (v->pw[i] > maxw) maxw = v->pw[i];
    double z = (area_w - 2 * GAP) / maxw;
    return CLAMP(z, 0.2, 3.0);
}
static int zkey(double z) { return (int)(z * 1000 + 0.5); }

static surface_t *cached_page(pdfw_t *v, int p, double z, bool render, bool *rendered) {
    int zk = zkey(z);
    for (int i = 0; i < CACHE; i++) if (v->cache[i].s && v->cache[i].page == p && v->cache[i].zkey == zk) { v->cache[i].used = ++v->clock; return v->cache[i].s; }
    if (!render) return NULL;
    int slot = 0;
    for (int i = 0; i < CACHE; i++) { if (!v->cache[i].s) { slot = i; break; } if (v->cache[i].used < v->cache[slot].used) slot = i; }
    if (v->cache[slot].s) surface_free(v->cache[slot].s);
    v->cache[slot].s = render_page(v->doc, p, z, NULL, true);
    v->cache[slot].page = p; v->cache[slot].zkey = zk; v->cache[slot].used = ++v->clock;
    *rendered = true;
    return v->cache[slot].s;
}
static surface_t *cached_thumb(pdfw_t *v, int p, bool render, bool *rendered) {
    for (int i = 0; i < THUMBS; i++) if (v->thumb[i].s && v->thumb[i].page == p) { v->thumb[i].used = ++v->clock; return v->thumb[i].s; }
    if (!render) return NULL;
    int slot = 0;
    for (int i = 0; i < THUMBS; i++) { if (!v->thumb[i].s) { slot = i; break; } if (v->thumb[i].used < v->thumb[slot].used) slot = i; }
    if (v->thumb[slot].s) surface_free(v->thumb[slot].s);
    double z = 110.0 / MAX(1.0, MAX(v->pw[p], v->ph[p]));
    v->thumb[slot].s = render_page(v->doc, p, z, NULL, true);
    v->thumb[slot].page = p; v->thumb[slot].used = ++v->clock;
    *rendered = true;
    return v->thumb[slot].s;
}

static void free_caches(pdfw_t *v) {
    for (int i = 0; i < CACHE; i++) if (v->cache[i].s) { surface_free(v->cache[i].s); v->cache[i].s = NULL; }
    for (int i = 0; i < THUMBS; i++) if (v->thumb[i].s) { surface_free(v->thumb[i].s); v->thumb[i].s = NULL; }
}

static void info_str(pdfw_t *v, const char *key, char *out, int n) {
    out[0] = 0;
    pdf_obj *s = pdf_dict_get(v->doc, pdf_info(v->doc), key);
    if (!s || s->type != PO_STRING) return;
    int k = 0;
    if (s->n >= 2 && s->v.str[0] == 0xFE && s->v.str[1] == 0xFF) {   /* UTF-16BE */
        for (u32 i = 2; i + 1 < s->n && k < n - 5; i += 2) { u32 c = (u32)s->v.str[i] << 8 | s->v.str[i + 1]; if (c >= 32) k += utf8_encode(c, out + k); }
    } else {
        for (u32 i = 0; i < s->n && k < n - 5; i++) { u32 c = s->v.str[i]; if (c >= 128 && c < 160) c = winansi_hi[c - 128] ? winansi_hi[c - 128] : c; if (c >= 32) k += utf8_encode(c, out + k); }
    }
    out[k] = 0;
}

static void doc_ready(pdfw_t *v) {
    v->locked = false;
    v->npages = pdf_page_count(v->doc);
    v->pw = kcalloc((usize)MAX(1, v->npages), sizeof(double));
    v->ph = kcalloc((usize)MAX(1, v->npages), sizeof(double));
    v->text = kcalloc((usize)MAX(1, v->npages), sizeof(char *));
    for (int i = 0; i < v->npages; i++) page_size(v->doc, i, &v->pw[i], &v->ph[i]);
    info_str(v, "Title", v->title, sizeof v->title);
    info_str(v, "Author", v->author, sizeof v->author);
    info_str(v, "Producer", v->producer, sizeof v->producer);
}

static int page_top(pdfw_t *v, int p, double z) {
    int y = GAP;
    for (int i = 0; i < p && i < v->npages; i++) y += (int)(v->ph[i] * z) + GAP;
    return y;
}
static void go_page(pdfw_t *v, int p, double z) { if (p < 0) p = 0; if (p >= v->npages) p = v->npages - 1; v->scroll = page_top(v, p, z) - GAP / 2; v->cur = p; }

static char *page_text(pdfw_t *v, int p) {
    if (!v->text || p < 0 || p >= v->npages) return NULL;
    if (!v->text[p]) {
        sbuf_t b = {0};
        render_page(v->doc, p, 1, &b, false);
        sb_putc(&b, 0);
        v->text[p] = b.p ? b.p : NULL;
        if (!v->text[p]) { v->text[p] = kmalloc(1); if (v->text[p]) v->text[p][0] = 0; }
    }
    return v->text[p];
}
/* busca sem diferenciar maiúsculas (ASCII) */
static bool has_term(const char *t, const char *q) {
    if (!t || !q[0]) return false;
    usize ql = strlen(q);
    for (; *t; t++) if (!strncasecmp(t, q, ql)) return true;
    return false;
}


static void pdf_paint(window_t *w, ui_t *u) {
    pdfw_t *v = w->data;
    surface_t *s = u->s;
    /* a barra lateral é do WM (o botão dele alterna sidebar_w); bloqueado, ela fica guardada */
    if (v->locked && w->sidebar_w) { w->sidebar_saved = w->sidebar_w; w->sidebar_w = 0; }
    else if (!v->locked && !w->sidebar_w && !w->sidebar_saved) w->sidebar_w = 170;
    int sb = w->sidebar_w;
    int top = w->toolbar_h;
    rect_t area = rect_make(sb, top, u->cw - sb - (v->info ? 240 : 0), u->ch - top);
    gfx_fill(s, sb, top, u->cw - sb, u->ch - top, T.dark ? RGB(40, 40, 42) : RGB(226, 226, 230));
    double z = v->locked ? 1 : eff_zoom(v, area.w);
    /* barra de ferramentas */
    char sub[64];
    if (v->npages) snprintf(sub, sizeof sub, "Página %d de %d", v->cur + 1, v->npages); else sub[0] = 0;
    int tx = u->cw - 12 - 190;
    int title_x = sb ? sb + 16 : 140;
    ui_title(u, title_x, 4, 36, MAX(60, tx - title_x - 16 - 150), v->name, v->locked ? "Protegido por senha" : sub);
    if (!v->locked) {
        if (ui_searchfield(u, 141000, rect_make(tx, TOOLBAR_Y(28), 190, 28), v->query, sizeof v->query)) {}
        tx -= 8 + 50;
        if (ui_toolbar_button(u, UI_ID, rect_make(tx, TOOLBAR_Y(28), 50, 28), "Info", true)) v->info = !v->info;
        tx -= 8 + 34;
        if (ui_toolbar_button(u, UI_ID, rect_make(tx, TOOLBAR_Y(28), 34, 28), "+", true)) { double c = eff_zoom(v, area.w); v->zoom = MIN(6.0, c * 1.25); }
        tx -= 4 + 58;
        char zl[16];
        snprintf(zl, sizeof zl, "%d%%", (int)(z * 100 + 0.5));
        if (ui_toolbar_button(u, UI_ID, rect_make(tx, TOOLBAR_Y(28), 58, 28), v->zoom ? zl : "Ajustar", true)) { v->zoom = v->zoom ? 0 : 1; v->scroll_x = 0; }
        tx -= 4 + 34;
        if (ui_toolbar_button(u, UI_ID, rect_make(tx, TOOLBAR_Y(28), 34, 28), "−", true)) { double c = eff_zoom(v, area.w); v->zoom = MAX(0.1, c / 1.25); }
    }
    /* documento cifrado: pede a senha */
    if (v->locked) {
        rect_t b = rect_make(area.x + (area.w - 340) / 2, area.y + area.h / 2 - 90, 340, 170);
        gfx_round_rect(s, b.x, b.y, b.w, b.h, 12, T.content_bg);
        ui_label_center(u, rect_make(b.x, b.y + 18, b.w, 20), "Este documento está protegido.", FONT_SEMIBOLD, 14, T.text);
        ui_label_center(u, rect_make(b.x, b.y + 42, b.w, 18), "Digite a senha para abrir.", FONT_REGULAR, 12.5f, T.text2);
        ui_textfield(u, 141100, rect_make(b.x + 30, b.y + 74, b.w - 60, 28), v->pass, sizeof v->pass, "Senha");
        bool go = ui_button_style(u, UI_ID, rect_make(b.x + b.w - 30 - 100, b.y + 118, 100, 28), "Abrir", BTN_FILLED | BTN_DEFAULT, v->pass[0] != 0, NULL);
        if ((go || (u->key == KEY_ENTER && v->pass[0])) && pdf_unlock(v->doc, v->pass)) { doc_ready(v); u->repaint = true; }
        else if (go || (u->key == KEY_ENTER && v->pass[0])) { v->pass[0] = 0; notify("Senha incorreta", v->name); }
        return;
    }
    if (!v->npages) { ui_label_center(u, area, "Este PDF não tem páginas que o mOS consiga ler.", FONT_SEMIBOLD, 15, T.text2); return; }
    bool rendered = false;
    /* barra lateral: miniaturas */
    if (sb) {
        static int side_scroll;
        rect_t sv = rect_make(0, top, sb, u->ch - top);
        rect_t pc = surface_push_clip(s, sv);
        int y = top + 12 - side_scroll;
        for (int i = 0; i < v->npages; i++) {
            int th = (int)(110 * v->ph[i] / MAX(1.0, MAX(v->pw[i], v->ph[i]))), tw = (int)(110 * v->pw[i] / MAX(1.0, MAX(v->pw[i], v->ph[i])));
            rect_t r = rect_make((sb - tw) / 2, y, tw, th);
            if (r.y + r.h + 20 >= top && r.y < u->ch) {
                if (i == v->cur) gfx_round_rect(s, r.x - 6, r.y - 6, r.w + 12, r.h + 30, 8, T.sidebar_sel);
                surface_t *t = cached_thumb(v, i, !rendered, &rendered);
                gfx_shadow(s, r.x, r.y, r.w, r.h, 1, 6, 50, 1);
                if (t) gfx_blit(s, t, r.x + (r.w - t->w) / 2, r.y + (r.h - t->h) / 2);
                else gfx_fill(s, r.x, r.y, r.w, r.h, RGB(255, 255, 255));
                char n[12];
                snprintf(n, sizeof n, "%d", i + 1);
                ui_label_center(u, rect_make(0, r.y + r.h + 4, sb, 16), n, FONT_REGULAR, 11, T.text2);
                if (ui_clicked(u, 142000 + (i % 4000), rect_make(r.x - 6, r.y - 6, r.w + 12, r.h + 30))) go_page(v, i, z);
            }
            y += th + 34;
        }
        surface_pop_clip(s, pc);
        ui_scroll(u, 141200, sv, y + side_scroll - top + 12, &side_scroll);
    }
    /* páginas */
    int total_h = page_top(v, v->npages, z);
    int maxw = 0;
    for (int i = 0; i < v->npages; i++) maxw = MAX(maxw, (int)(v->pw[i] * z));
    rect_t pc = surface_push_clip(s, area);
    int cur = -1;
    for (int i = 0, y = GAP; i < v->npages; i++) {
        int pw = (int)(v->pw[i] * z), ph = (int)(v->ph[i] * z);
        int px = area.x + MAX(GAP, (area.w - pw) / 2) - v->scroll_x, py = area.y + y - v->scroll;
        if (py + ph >= area.y && py < area.y + area.h) {
            if (cur < 0 || (py <= area.y + area.h / 3)) cur = i;
            gfx_shadow(s, px, py, pw, ph, 1, 10, 60, 2);
            surface_t *pg = cached_page(v, i, z, !rendered, &rendered);
            if (pg) gfx_blit(s, pg, px, py);
            else { gfx_fill(s, px, py, pw, ph, RGB(255, 255, 255)); ui_spinner(u, px + pw / 2, py + MIN(ph / 2, area.h / 2), 10); }
        }
        y += ph + GAP;
    }
    surface_pop_clip(s, pc);
    if (cur >= 0) v->cur = cur;
    if (rendered) u->repaint = true;
    ui_scroll(u, 141300, area, total_h + GAP, &v->scroll);
    if (maxw + 2 * GAP > area.w) {
        if (u->wheel_x && ui_hit(u, area)) { v->scroll_x = CLAMP(v->scroll_x + u->wheel_x * 30, 0, maxw + 2 * GAP - area.w); u->wheel_x = 0; }
    } else v->scroll_x = 0;
    if (u->wheel && ui_hit(u, area) && (u->mods & MOD_CMD)) { v->zoom = CLAMP(z * (u->wheel > 0 ? 1.12 : 1 / 1.12), 0.1, 6.0); u->wheel = 0; }
    /* busca: extrai o texto aos poucos e vai para a próxima página com o termo */
    if (strcmp(v->query, v->last_query)) { snprintf(v->last_query, sizeof v->last_query, "%s", v->query); v->hits = -1; v->hit_page = v->cur - 1; v->searching = v->query[0] != 0; }
    if (v->searching) {
        int budget = 3;
        while (budget-- > 0 && v->text_done < v->npages) page_text(v, v->text_done++);
        if (v->text_done >= v->npages) {
            v->searching = false;
            v->hits = 0;
            for (int i = 0; i < v->npages; i++) if (has_term(v->text[i], v->query)) v->hits++;
            for (int k = 1; k <= v->npages; k++) { int p = (v->hit_page + k) % v->npages; if (has_term(v->text[p], v->query)) { v->hit_page = p; go_page(v, p, z); break; } }
        }
        u->repaint = true;
    }
    if (v->query[0]) {
        char t[80];
        if (v->searching) snprintf(t, sizeof t, "Procurando… %d de %d páginas", v->text_done, v->npages);
        else if (v->hits > 0) snprintf(t, sizeof t, "“%s” em %d página%s — Enter para a próxima", v->query, v->hits, v->hits == 1 ? "" : "s");
        else snprintf(t, sizeof t, "Nenhum resultado para “%s”", v->query);
        int tw = text_width(font_get(FONT_MEDIUM), 12, t) + 24;
        rect_t r = rect_make(area.x + (area.w - tw) / 2, area.y + area.h - 40, tw, 26);
        gfx_round_rect(s, r.x, r.y, r.w, r.h, 13, RGBA(30, 30, 34, 210));
        ui_label_center(u, r, t, FONT_MEDIUM, 12, RGB(255, 255, 255));
        if (u->key == KEY_ENTER && u->focus == 141000 && !v->searching && v->hits > 0) {
            for (int k = 1; k <= v->npages; k++) { int p = (v->hit_page + k) % v->npages; if (has_term(v->text[p], v->query)) { v->hit_page = p; go_page(v, p, z); break; } }
            u->key_used = true;
        }
    }
    /* inspetor */
    if (v->info) {
        rect_t r = rect_make(u->cw - 240, top, 240, u->ch - top);
        gfx_fill(s, r.x, r.y, r.w, r.h, T.content_bg);
        gfx_fill(s, r.x, r.y, 1, r.h, T.separator);
        int y = r.y + 16;
        ui_label(u, r.x + 16, y, "Informações", FONT_BOLD, 15, T.text);
        y += 32;
        vnode_t *f = vfs_lookup(v->path);
        int ma = 1, mi = 0;
        pdf_version(v->doc, &ma, &mi);
        char rows[7][160];
        const char *keys[7] = {"Título", "Autor", "Produtor", "Páginas", "Tamanho da página", "Versão do PDF", "Tamanho do arquivo"};
        snprintf(rows[0], 160, "%s", v->title[0] ? v->title : "—");
        snprintf(rows[1], 160, "%s", v->author[0] ? v->author : "—");
        snprintf(rows[2], 160, "%s", v->producer[0] ? v->producer : "—");
        snprintf(rows[3], 160, "%d", v->npages);
        snprintf(rows[4], 160, "%d × %d pt (%d × %d mm)", (int)v->pw[v->cur], (int)v->ph[v->cur], (int)(v->pw[v->cur] * 25.4 / 72 + 0.5), (int)(v->ph[v->cur] * 25.4 / 72 + 0.5));
        snprintf(rows[5], 160, "%d.%d%s", ma, mi, pdf_is_encrypted(v->doc) ? " (cifrado)" : "");
        snprintf(rows[6], 160, "%u KB", f ? (unsigned)(f->size / 1024) : 0);
        for (int i = 0; i < 7; i++) {
            ui_label(u, r.x + 16, y, keys[i], FONT_REGULAR, 11.5f, T.text2);
            text_draw_ellipsis(s, font_get(FONT_REGULAR), 13, r.x + 16, y + 30, r.w - 32, T.text, rows[i]);
            y += 46;
        }
        if (ui_button_style(u, UI_ID, rect_make(r.x + 16, y, r.w - 32, 28), "Copiar Texto da Página", BTN_GRAY, true, NULL)) {
            char *t = page_text(v, v->cur);
            if (t) { clipboard_set(t, -1); notify("Texto copiado", sub); }
        }
    }
    /* teclado */
    if (u->key && !u->key_used && u->focus != 141000) {
        int step = 60, pageh = area.h - 40;
        bool cmd = u->mods & MOD_CMD;
        if (cmd && (u->key == '+' || u->key == '=')) { v->zoom = MIN(6.0, z * 1.25); u->key_used = true; }
        else if (cmd && u->key == '-') { v->zoom = MAX(0.1, z / 1.25); u->key_used = true; }
        else if (cmd && u->key == '0') { v->zoom = 1; u->key_used = true; }
        else if (cmd && u->key == '9') { v->zoom = 0; u->key_used = true; }
        else if (cmd && u->key == 'f') { u->focus = 141000; u->key_used = true; }
        else if (u->key == KEY_DOWN) { v->scroll += step; u->key_used = true; }
        else if (u->key == KEY_UP) { v->scroll -= step; u->key_used = true; }
        else if (u->key == KEY_PGDN || u->key == ' ') { v->scroll += pageh; u->key_used = true; }
        else if (u->key == KEY_PGUP) { v->scroll -= pageh; u->key_used = true; }
        else if (u->key == KEY_RIGHT && !cmd) { go_page(v, v->cur + 1, z); u->key_used = true; }
        else if (u->key == KEY_LEFT && !cmd) { go_page(v, v->cur - 1, z); u->key_used = true; }
        else if (u->key == KEY_HOME) { v->scroll = 0; u->key_used = true; }
        else if (u->key == KEY_END) { v->scroll = total_h; u->key_used = true; }
        v->scroll = CLAMP(v->scroll, 0, MAX(0, total_h + GAP - area.h));
    }
    /* o zoom mudou: mantém a página do topo no lugar */
    if (v->zoom_used && kit_fabs(v->zoom_used - z) > 1e-6) {
        double ratio = z / v->zoom_used;
        v->scroll = (int)(v->scroll * ratio);
    }
    v->zoom_used = z;
}

static void pdf_close_win(window_t *w) {
    pdfw_t *v = w->data;
    if (!v) return;
    free_caches(v);
    if (v->text) for (int i = 0; i < v->npages; i++) kfree(v->text[i]);
    kfree(v->text);
    kfree(v->pw); kfree(v->ph);
    if (v->doc) pdf_close(v->doc);
    kfree(v);
    w->data = NULL;
}

bool pdfview_is_pdf(const char *path) {
    vnode_t *n = vfs_lookup(path);
    if (!n || n->dir) return false;
    if (!strcasecmp(vfs_ext(n->name), "pdf")) return true;
    if (vfs_paged(n)) vfs_ensure(n);
    return n->data && n->size >= 5 && !memcmp(n->data, "%PDF-", 5);
}

void pdfview_open_file(const char *path) {
    vnode_t *n = vfs_lookup(path);
    if (!n || n->dir) return;
    vfs_ensure(n);
    if (!n->data || !n->size) { notify("Não foi possível abrir o PDF", n->name); return; }
    pdf_doc *doc = pdf_open(n->data, n->size);
    if (!doc) { notify("O arquivo não é um PDF válido", n->name); return; }
    pdfw_t *v = kcalloc(1, sizeof(pdfw_t));
    if (!v) { pdf_close(doc); return; }
    v->doc = doc;
    snprintf(v->path, sizeof v->path, "%s", path);
    snprintf(v->name, sizeof v->name, "%s", n->name);
    if (pdf_is_encrypted(doc) && !pdf_is_unlocked(doc)) v->locked = true;
    else doc_ready(v);
    window_t *win = wm_create(&app_visualizador, v->name, -1, -1, 900, 760, WIN_RESIZABLE);
    if (!win) { pdf_close_win(&(window_t){.data = v}); return; }
    app_visualizador.running = true;
    win->data = v;
    win->paint = pdf_paint;
    win->on_close = pdf_close_win;
    win->toolbar_h = TOOLBAR_H;
    win->min_w = 520;
    win->min_h = 400;
    if (!v->locked) win->sidebar_w = 170;
    win->title_x = -1;
    kprintf("pdfview: %s (%d páginas%s)\n", path, v->npages, v->locked ? ", cifrado" : "");
}
