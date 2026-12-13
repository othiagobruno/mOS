/*
 * mOS libSystem — CoreGraphics: regiões (CGRegion e as operações CGS* do window server privado).
 *
 * No macOS CGRegionRef e CGSRegionRef são o mesmo objeto: uma lista de retângulos que não se sobrepõem. Aqui a
 * região é a mesma estrutura que o corpus2.c já cria (CGSNewRegionWithRect, CGSReleaseRegion, CGSRegionEnumerator,
 * CGSNextRect): {retângulos, quantidade, cursor}. Toda região que sai daqui está na forma canônica em faixas
 * ("y-x banded", a do X11 e a do QuickDraw): faixas horizontais de cima para baixo, cada uma com intervalos em x
 * disjuntos e ordenados, e duas faixas vizinhas com os mesmos intervalos viram uma só. Com isso igualdade é comparar
 * listas, a caixa é imediata e o enumerador entrega os retângulos na ordem de leitura.
 *
 * As operações booleanas varrem as bordas em y; em cada faixa juntam os intervalos de cada operando e combinam por
 * varredura em x (união, interseção, diferença, ou-exclusivo). Inset/outset é erosão/dilatação por retângulo,
 * separável: primeiro em x (encolhe ou alarga cada intervalo máximo da faixa), depois em y (o mesmo na região
 * transposta, onde os intervalos são as colunas máximas).
 *
 * Contagem de referências: a estrutura do corpus2.c não tem campo para isso, e o CGSReleaseRegion de lá libera na
 * hora. Retain/Release (CGRegionRetain, CGSRegionRetain) contam numa tabela à parte; sem entrada, a região tem uma
 * referência só e o Release libera. Não é objeto CF: CFRelease numa região não vale (igual à do corpus2.c).
 */
#include <stdbool.h>
#include "foundation.h"

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
int memcmp(const void *a, const void *b, size_t n);
double floor(double);
double ceil(double);

typedef double CGFloat;
typedef struct { CGFloat x, y; } CGPoint;
typedef struct { CGFloat width, height; } CGSize;
typedef struct { CGPoint origin; CGSize size; } CGRect;
typedef struct { CGFloat a, b, c, d, tx, ty; } CGAffineTransform;
typedef i32 CGError;
enum { kCGErrorSuccess = 0, kCGErrorFailure = 1000, kCGErrorIllegalArgument = 1001 };

/* o layout de corpus2.c (c2rect_t / cgs_region_t): retângulo como x, y, largura, altura */
typedef struct { double x, y, w, h; } rg_rect_t;
typedef struct { rg_rect_t *r; int n; int cur; } rg_t;

int CGSReleaseRegion(void *g);                    /* corpus2.c: libera r e a estrutura */

/* ---------------------------------------------------------------- contagem de referências */
typedef struct { const void *p; int refs; } rg_ref_t;
static rg_ref_t *g_refs;
static int g_nrefs, g_caprefs;
static volatile int g_reflock;
static void ref_lock(void) { while (__sync_lock_test_and_set(&g_reflock, 1)) { } }
static void ref_unlock(void) { __sync_lock_release(&g_reflock); }
static void rg_retain(const void *p) {
    if (!p) return;
    ref_lock();
    for (int i = 0; i < g_nrefs; i++) if (g_refs[i].p == p) { g_refs[i].refs++; ref_unlock(); return; }
    if (g_nrefs == g_caprefs) {
        int nc = g_caprefs ? g_caprefs * 2 : 32;
        rg_ref_t *n = realloc(g_refs, sizeof *n * (size_t)nc);
        if (!n) { ref_unlock(); return; }
        g_refs = n; g_caprefs = nc;
    }
    g_refs[g_nrefs].p = p;
    g_refs[g_nrefs].refs = 2;                     /* a de quem criou mais esta */
    g_nrefs++;
    ref_unlock();
}
static void rg_release(void *p) {
    if (!p) return;
    ref_lock();
    for (int i = 0; i < g_nrefs; i++) if (g_refs[i].p == p) {
        if (--g_refs[i].refs > 1) { ref_unlock(); return; }
        g_refs[i] = g_refs[--g_nrefs];            /* volta a ter uma referência: sai da tabela */
        ref_unlock();
        return;
    }
    ref_unlock();
    CGSReleaseRegion(p);
}

/* ---------------------------------------------------------------- construção */
typedef struct { rg_rect_t *r; int n, cap; } rbuf_t;
static int rb_push(rbuf_t *b, double x, double y, double w, double h) {
    if (b->n == b->cap) {
        int nc = b->cap ? b->cap * 2 : 16;
        rg_rect_t *n = realloc(b->r, sizeof *n * (size_t)nc);
        if (!n) return 0;
        b->r = n; b->cap = nc;
    }
    rg_rect_t *o = &b->r[b->n++];
    o->x = x; o->y = y; o->w = w; o->h = h;
    return 1;
}
static rg_t *rg_wrap(rbuf_t *b) {
    rg_t *g = calloc(1, sizeof *g);
    if (!g) { free(b->r); return 0; }
    if (b->n) { g->r = b->r; g->n = b->n; }
    else free(b->r);
    return g;
}
static const rg_t *rg_of(const void *p) { return (const rg_t *)p; }

/* ordenação simples (as listas são pequenas: janelas, recortes) */
static void sort_d(double *v, int n) {
    for (int i = 1; i < n; i++) {
        double k = v[i];
        int j = i - 1;
        while (j >= 0 && v[j] > k) { v[j + 1] = v[j]; j--; }
        v[j + 1] = k;
    }
}
static int uniq_d(double *v, int n) {
    int m = 0;
    for (int i = 0; i < n; i++) if (!m || v[m - 1] != v[i]) v[m++] = v[i];
    return m;
}

/* intervalos em x de uma lista de retângulos que cobrem toda a faixa [y0, y1): unidos e ordenados */
typedef struct { double *v; int n, cap; } ibuf_t;           /* pares (x0, x1) */
static int ib_push(ibuf_t *b, double x0, double x1) {
    if (b->n + 2 > b->cap) {
        int nc = b->cap ? b->cap * 2 : 32;
        double *n = realloc(b->v, sizeof *n * (size_t)nc);
        if (!n) return 0;
        b->v = n; b->cap = nc;
    }
    b->v[b->n++] = x0;
    b->v[b->n++] = x1;
    return 1;
}
static void band_intervals(const rg_rect_t *r, int n, double y0, double y1, ibuf_t *out) {
    out->n = 0;
    for (int i = 0; i < n; i++) {
        if (r[i].w <= 0 || r[i].h <= 0) continue;
        if (r[i].y <= y0 && r[i].y + r[i].h >= y1) ib_push(out, r[i].x, r[i].x + r[i].w);
    }
    /* ordena por x0 e funde os que se tocam ou se sobrepõem */
    int k = out->n / 2;
    for (int i = 1; i < k; i++) {
        double a = out->v[2 * i], b = out->v[2 * i + 1];
        int j = i - 1;
        while (j >= 0 && out->v[2 * j] > a) { out->v[2 * j + 2] = out->v[2 * j]; out->v[2 * j + 3] = out->v[2 * j + 1]; j--; }
        out->v[2 * j + 2] = a; out->v[2 * j + 3] = b;
    }
    int m = 0;
    for (int i = 0; i < k; i++) {
        double a = out->v[2 * i], b = out->v[2 * i + 1];
        if (m && a <= out->v[2 * m - 1]) { if (b > out->v[2 * m - 1]) out->v[2 * m - 1] = b; }
        else { out->v[2 * m] = a; out->v[2 * m + 1] = b; m++; }
    }
    out->n = 2 * m;
}
static int in_iv(const ibuf_t *b, double x0, double x1) {
    for (int i = 0; i + 1 < b->n; i += 2) if (b->v[i] <= x0 && b->v[i + 1] >= x1) return 1;
    return 0;
}
enum { OP_UNION, OP_INTER, OP_DIFF, OP_XOR };
static int op_keep(int op, int a, int b) {
    switch (op) {
    case OP_UNION: return a || b;
    case OP_INTER: return a && b;
    case OP_DIFF: return a && !b;
    default: return a != b;
    }
}
/* resultado de a OP b, na forma canônica */
static rg_t *rg_op(const rg_rect_t *ar, int an, const rg_rect_t *br, int bn, int op) {
    rbuf_t out = {0, 0, 0};
    int ne = 2 * (an + bn);
    double *ys = malloc(sizeof(double) * (size_t)(ne ? ne : 1));
    if (!ys) return 0;
    int k = 0;
    for (int i = 0; i < an; i++) if (ar[i].w > 0 && ar[i].h > 0) { ys[k++] = ar[i].y; ys[k++] = ar[i].y + ar[i].h; }
    for (int i = 0; i < bn; i++) if (br[i].w > 0 && br[i].h > 0) { ys[k++] = br[i].y; ys[k++] = br[i].y + br[i].h; }
    sort_d(ys, k);
    k = uniq_d(ys, k);
    ibuf_t ia = {0, 0, 0}, ib = {0, 0, 0}, xs = {0, 0, 0}, cur = {0, 0, 0}, prev = {0, 0, 0};
    int prev_start = -1;                          /* índice em out do primeiro retângulo da faixa anterior */
    double prev_y1 = 0;
    for (int bi = 0; bi + 1 < k; bi++) {
        double y0 = ys[bi], y1 = ys[bi + 1];
        band_intervals(ar, an, y0, y1, &ia);
        band_intervals(br, bn, y0, y1, &ib);
        /* bordas em x dos dois lados */
        xs.n = 0;
        for (int i = 0; i < ia.n; i++) ib_push(&xs, ia.v[i], ia.v[i]);
        for (int i = 0; i < ib.n; i++) ib_push(&xs, ib.v[i], ib.v[i]);
        int nx = 0;
        for (int i = 0; i < xs.n; i += 2) xs.v[nx++] = xs.v[i];
        sort_d(xs.v, nx);
        nx = uniq_d(xs.v, nx);
        cur.n = 0;
        for (int i = 0; i + 1 < nx; i++) {
            double x0 = xs.v[i], x1 = xs.v[i + 1];
            if (!op_keep(op, in_iv(&ia, x0, x1), in_iv(&ib, x0, x1))) continue;
            if (cur.n && cur.v[cur.n - 1] == x0) cur.v[cur.n - 1] = x1;   /* segmento contíguo */
            else ib_push(&cur, x0, x1);
        }
        if (!cur.n) { prev.n = 0; prev_start = -1; continue; }
        /* mesma lista de intervalos e faixa colada na anterior: estica a anterior */
        if (prev_start >= 0 && prev_y1 == y0 && prev.n == cur.n && !memcmp(prev.v, cur.v, sizeof(double) * (size_t)cur.n)) {
            for (int i = prev_start; i < out.n; i++) out.r[i].h = y1 - out.r[i].y;
            prev_y1 = y1;
            continue;
        }
        prev_start = out.n;
        for (int i = 0; i + 1 < cur.n; i += 2) rb_push(&out, cur.v[i], y0, cur.v[i + 1] - cur.v[i], y1 - y0);
        prev.n = 0;
        for (int i = 0; i < cur.n; i++) ib_push(&prev, cur.v[i], cur.v[i]);
        for (int i = 0; i < cur.n; i++) prev.v[i] = cur.v[i];
        prev.n = cur.n;
        prev_y1 = y1;
    }
    free(ys); free(ia.v); free(ib.v); free(xs.v); free(cur.v); free(prev.v);
    return rg_wrap(&out);
}
static rg_t *rg_norm(const rg_rect_t *r, int n) { return rg_op(r, n, 0, 0, OP_UNION); }
static rg_t *rg_copy(const rg_t *g) {
    rbuf_t b = {0, 0, 0};
    for (int i = 0; g && i < g->n; i++) rb_push(&b, g->r[i].x, g->r[i].y, g->r[i].w, g->r[i].h);
    return rg_wrap(&b);
}
static rg_rect_t rect_in(CGRect r) {
    rg_rect_t o;
    if (r.size.width < 0) { r.origin.x += r.size.width; r.size.width = -r.size.width; }
    if (r.size.height < 0) { r.origin.y += r.size.height; r.size.height = -r.size.height; }
    o.x = r.origin.x; o.y = r.origin.y; o.w = r.size.width; o.h = r.size.height;
    if (o.x != o.x || o.y != o.y || o.x - o.x != 0 || o.y - o.y != 0) o.w = o.h = 0;   /* nulo/NaN: vazio */
    return o;
}
static CGRect rect_out(const rg_rect_t *r) { CGRect o = {{r->x, r->y}, {r->w, r->h}}; return o; }
static rg_t *rg_op2(const void *a, const void *b, int op) {
    const rg_t *x = rg_of(a), *y = rg_of(b);
    return rg_op(x ? x->r : 0, x ? x->n : 0, y ? y->r : 0, y ? y->n : 0, op);
}
static rg_t *rg_op_rect(const void *a, CGRect r, int op) {
    const rg_t *x = rg_of(a);
    rg_rect_t k = rect_in(r);
    return rg_op(x ? x->r : 0, x ? x->n : 0, &k, 1, op);
}
static rg_t *rg_offset(const void *a, double dx, double dy) {
    rg_t *g = rg_copy(rg_of(a));
    for (int i = 0; g && i < g->n; i++) { g->r[i].x += dx; g->r[i].y += dy; }
    return g;
}
/* erosão (d > 0) ou dilatação (d < 0) em x: cada intervalo máximo da faixa encolhe/alarga d de cada lado */
static rg_t *inset_x(const rg_t *g, double d) {
    rbuf_t b = {0, 0, 0};
    for (int i = 0; g && i < g->n; i++) {
        double w = g->r[i].w - 2 * d;
        if (w > 0) rb_push(&b, g->r[i].x + d, g->r[i].y, w, g->r[i].h);
    }
    rg_t *o = rg_norm(b.r, b.n);              /* dilatar pode sobrepor intervalos vizinhos: refaz as faixas */
    free(b.r);
    return o;
}
static rg_t *transpose(const rg_t *g) {
    rbuf_t b = {0, 0, 0};
    for (int i = 0; g && i < g->n; i++) rb_push(&b, g->r[i].y, g->r[i].x, g->r[i].h, g->r[i].w);
    rg_t *o = rg_norm(b.r, b.n);
    free(b.r);
    return o;
}
static rg_t *rg_inset(const void *a, double dx, double dy) {
    rg_t *x = inset_x(rg_of(a), dx);
    if (!x) return 0;
    rg_t *t = transpose(x);
    CGSReleaseRegion(x);
    if (!t) return 0;
    rg_t *ty = inset_x(t, dy);
    CGSReleaseRegion(t);
    if (!ty) return 0;
    rg_t *o = transpose(ty);
    CGSReleaseRegion(ty);
    return o;
}
/* transformação: cada retângulo vira a caixa da sua imagem (exato para escala, translação e giros de 90°) */
static rg_t *rg_transform(const void *a, CGAffineTransform t) {
    const rg_t *g = rg_of(a);
    rbuf_t b = {0, 0, 0};
    for (int i = 0; g && i < g->n; i++) {
        double xs[2] = {g->r[i].x, g->r[i].x + g->r[i].w}, ys[2] = {g->r[i].y, g->r[i].y + g->r[i].h};
        double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        for (int k = 0; k < 4; k++) {
            double px = xs[k & 1], py = ys[k >> 1];
            double qx = t.a * px + t.c * py + t.tx, qy = t.b * px + t.d * py + t.ty;
            if (!k || qx < x0) x0 = qx;
            if (!k || qx > x1) x1 = qx;
            if (!k || qy < y0) y0 = qy;
            if (!k || qy > y1) y1 = qy;
        }
        rb_push(&b, x0, y0, x1 - x0, y1 - y0);
    }
    rg_t *o = rg_norm(b.r, b.n);
    free(b.r);
    return o;
}
static bool rg_empty(const void *a) { const rg_t *g = rg_of(a); return !g || g->n == 0; }
static CGRect rg_bounds(const void *a) {
    const rg_t *g = rg_of(a);
    CGRect r = {{0, 0}, {0, 0}};
    if (!g || !g->n) return r;
    double x0 = g->r[0].x, y0 = g->r[0].y, x1 = x0 + g->r[0].w, y1 = y0 + g->r[0].h;
    for (int i = 1; i < g->n; i++) {
        if (g->r[i].x < x0) x0 = g->r[i].x;
        if (g->r[i].y < y0) y0 = g->r[i].y;
        if (g->r[i].x + g->r[i].w > x1) x1 = g->r[i].x + g->r[i].w;
        if (g->r[i].y + g->r[i].h > y1) y1 = g->r[i].y + g->r[i].h;
    }
    r.origin.x = x0; r.origin.y = y0; r.size.width = x1 - x0; r.size.height = y1 - y0;
    return r;
}
static bool rg_equal(const void *a, const void *b) {
    rg_t *x = rg_op2(a, b, OP_XOR);               /* aceita regiões de fora (corpus2.c) que não estejam canônicas */
    bool e = rg_empty(x);
    if (x) CGSReleaseRegion(x);
    return e;
}
/* b ⊆ a */
static bool rg_contains(const void *a, const void *b) {
    rg_t *x = rg_op2(b, a, OP_DIFF);
    bool e = rg_empty(x);
    if (x) CGSReleaseRegion(x);
    return e;
}
static bool rg_intersects(const void *a, const void *b) {
    rg_t *x = rg_op2(a, b, OP_INTER);
    bool e = rg_empty(x);
    if (x) CGSReleaseRegion(x);
    return !e;
}
static bool rg_has_point(const void *a, CGPoint p) {
    const rg_t *g = rg_of(a);
    for (int i = 0; g && i < g->n; i++)
        if (p.x >= g->r[i].x && p.x < g->r[i].x + g->r[i].w && p.y >= g->r[i].y && p.y < g->r[i].y + g->r[i].h) return true;
    return false;
}
static rg_t *rg_from_rect(CGRect r) { rg_rect_t k = rect_in(r); return rg_norm(&k, 1); }

/* ================================================================ CGRegion (CoreGraphics) */
u64 CGRegionGetTypeID(void) { return 0x2B8; }
void *CGRegionRetain(void *r) { rg_retain(r); return r; }
void CGRegionRelease(void *r) { rg_release(r); }
void *CGRegionCreateEmptyRegion(void) { rbuf_t b = {0, 0, 0}; return rg_wrap(&b); }
void *CGRegionCreateWithRects(const CGRect *rects, size_t n) {
    rbuf_t b = {0, 0, 0};
    for (size_t i = 0; rects && i < n; i++) { rg_rect_t k = rect_in(rects[i]); rb_push(&b, k.x, k.y, k.w, k.h); }
    rg_t *g = rg_norm(b.r, b.n);
    free(b.r);
    return g;
}
void *CGRegionCreateCopy(const void *r) { return r ? rg_norm(rg_of(r)->r, rg_of(r)->n) : 0; }
void *CGRegionCreateUnionWithRect(const void *r, CGRect k) { return rg_op_rect(r, k, OP_UNION); }
void *CGRegionCreateIntersectionWithRect(const void *r, CGRect k) { return rg_op_rect(r, k, OP_INTER); }
void *CGRegionCreateUnionWithRegion(const void *a, const void *b) { return rg_op2(a, b, OP_UNION); }
void *CGRegionCreateIntersectionWithRegion(const void *a, const void *b) { return rg_op2(a, b, OP_INTER); }
void *CGRegionCreateDifferenceWithRegion(const void *a, const void *b) { return rg_op2(a, b, OP_DIFF); }
void *CGRegionCreateXORWithRegion(const void *a, const void *b) { return rg_op2(a, b, OP_XOR); }
void *CGRegionCreateWithOffset(const void *r, CGFloat dx, CGFloat dy) { return rg_offset(r, dx, dy); }
void *CGRegionCreateWithInset(const void *r, CGFloat dx, CGFloat dy) { return rg_inset(r, dx, dy); }
void *CGRegionCreateByTransformingRegion(const void *r, CGAffineTransform t) { return rg_transform(r, t); }
void *CGRegionCreateByScalingRegion(const void *r, CGFloat sx, CGFloat sy) {
    CGAffineTransform t = {sx, 0, 0, sy, 0, 0};
    return rg_transform(r, t);
}
bool CGRegionIsEmpty(const void *r) { return rg_empty(r); }
bool CGRegionIsRect(const void *r) { const rg_t *g = rg_of(r); return g && g->n == 1; }
bool CGRegionIsValid(const void *r) {
    const rg_t *g = rg_of(r);
    if (!g || g->n < 0 || (g->n && !g->r)) return false;
    for (int i = 0; i < g->n; i++) if (!(g->r[i].w >= 0) || !(g->r[i].h >= 0)) return false;
    return true;
}
CGRect CGRegionGetBoundingBox(const void *r) { return rg_bounds(r); }
bool CGRegionEqualToRegion(const void *a, const void *b) { return a == b || rg_equal(a, b); }
bool CGRegionContainsPoint(const void *r, CGPoint p) { return rg_has_point(r, p); }
bool CGRegionContainsRect(const void *r, CGRect k) {
    rg_t *x = rg_from_rect(k);
    bool v = !rg_empty(x) && rg_contains(r, x);
    if (x) CGSReleaseRegion(x);
    return v;
}
bool CGRegionContainsRegion(const void *a, const void *b) { return !rg_empty(b) && rg_contains(a, b); }
bool CGRegionIntersectsRect(const void *r, CGRect k) {
    rg_t *x = rg_from_rect(k);
    bool v = rg_intersects(r, x);
    if (x) CGSReleaseRegion(x);
    return v;
}
bool CGRegionIntersectsRegion(const void *a, const void *b) { return rg_intersects(a, b); }

/* enumerador: cópia própria da lista (a região pode ser liberada no meio), um retângulo por chamada, NULL no fim */
typedef struct { rg_t g; CGRect cur; } rg_enum_t;
void *CGRegionEnumeratorCreate(const void *r) {
    rg_enum_t *e = calloc(1, sizeof *e);
    if (!e) return 0;
    rg_t *c = rg_copy(rg_of(r));
    if (c) { e->g = *c; free(c); }
    return e;
}
const CGRect *CGRegionEnumeratorGetNextRect(void *en) {
    rg_enum_t *e = en;
    if (!e || e->g.cur >= e->g.n) return 0;
    e->cur = rect_out(&e->g.r[e->g.cur++]);
    return &e->cur;
}
void CGRegionEnumeratorRelease(void *en) { rg_enum_t *e = en; if (e) { free(e->g.r); free(e); } }

/* dados: formato do mOS (assinatura "mRGN", contagem, retângulos em double); só faz ida e volta dentro do mOS */
id CFDataCreate(void *alloc, const u8 *bytes, long n);
const u8 *CFDataGetBytePtr(id d);
long CFDataGetLength(id d);
#define RG_MAGIC 0x4E47526Du
id CGRegionCopyData(const void *r) {
    const rg_t *g = rg_of(r);
    int n = g ? g->n : 0;
    long len = 8 + (long)n * (long)sizeof(rg_rect_t);
    u8 *buf = malloc((size_t)len);
    if (!buf) return 0;
    u32 hdr[2] = {RG_MAGIC, (u32)n};
    memcpy(buf, hdr, 8);
    if (n) memcpy(buf + 8, g->r, (size_t)n * sizeof(rg_rect_t));
    id d = CFDataCreate(0, buf, len);
    free(buf);
    return d;
}
void *CGRegionCreateWithBytes(const void *bytes, size_t len) {
    u32 hdr[2];
    if (!bytes || len < 8) return 0;
    memcpy(hdr, bytes, 8);
    if (hdr[0] != RG_MAGIC || (size_t)hdr[1] > (len - 8) / sizeof(rg_rect_t)) return 0;
    return rg_norm((const rg_rect_t *)((const u8 *)bytes + 8), (int)hdr[1]);
}
void *CGRegionCreateWithData(id data) {
    if (!data) return 0;
    return CGRegionCreateWithBytes(CFDataGetBytePtr(data), (size_t)CFDataGetLength(data));
}

/* ================================================================ CGS (window server): mesma região, API de saída */
static CGError out_reg(rg_t *g, void **out) {
    if (!out) { if (g) CGSReleaseRegion(g); return kCGErrorIllegalArgument; }
    *out = g;
    return g ? kCGErrorSuccess : kCGErrorFailure;
}
CGError CGSNewEmptyRegion(void **out) { return out_reg((rg_t *)CGRegionCreateEmptyRegion(), out); }
CGError CGSNewRegionWithRectList(const CGRect *rects, int n, void **out) {
    if (n < 0 || (n && !rects)) return kCGErrorIllegalArgument;
    return out_reg((rg_t *)CGRegionCreateWithRects(rects, (size_t)n), out);
}
void *CGSRegionRetain(void *r) { rg_retain(r); return r; }
void CGSRegionRelease(void *r) { rg_release(r); }
CGError CGSCopyRegion(const void *r, void **out) { return r ? out_reg(rg_copy(rg_of(r)), out) : kCGErrorIllegalArgument; }
CGError CGSUnionRegion(const void *a, const void *b, void **out) { return out_reg(rg_op2(a, b, OP_UNION), out); }
CGError CGSIntersectRegion(const void *a, const void *b, void **out) { return out_reg(rg_op2(a, b, OP_INTER), out); }
CGError CGSDiffRegion(const void *a, const void *b, void **out) { return out_reg(rg_op2(a, b, OP_DIFF), out); }
CGError CGSXorRegion(const void *a, const void *b, void **out) { return out_reg(rg_op2(a, b, OP_XOR), out); }
CGError CGSUnionRegionWithRect(const void *a, const CGRect *r, void **out) {
    if (!r) return kCGErrorIllegalArgument;
    return out_reg(rg_op_rect(a, *r, OP_UNION), out);
}
CGError CGSIntersectRegionWithRect(const void *a, const CGRect *r, void **out) {
    if (!r) return kCGErrorIllegalArgument;
    return out_reg(rg_op_rect(a, *r, OP_INTER), out);
}
CGError CGSOffsetRegion(const void *a, CGFloat dx, CGFloat dy, void **out) { return out_reg(rg_offset(a, dx, dy), out); }
CGError CGSInsetRegion(const void *a, CGFloat dx, CGFloat dy, void **out) { return out_reg(rg_inset(a, dx, dy), out); }
CGError CGSTransformRegion(const void *a, CGAffineTransform t, void **out) { return out_reg(rg_transform(a, t), out); }
CGError CGSGetRegionBounds(const void *r, CGRect *out) {
    if (!out) return kCGErrorIllegalArgument;
    *out = rg_bounds(r);
    return kCGErrorSuccess;
}
bool CGSRegionIsEmpty(const void *r) { return rg_empty(r); }
bool CGSRegionIsRectangular(const void *r) {
    rg_t *g = r ? rg_norm(rg_of(r)->r, rg_of(r)->n) : 0;   /* a de fora pode ter um retângulo dividido em vários */
    bool v = g && g->n <= 1;
    if (g) CGSReleaseRegion(g);
    return v;
}
bool CGSRegionsEqual(const void *a, const void *b) { return a == b || rg_equal(a, b); }
/* como CGSRectInRegion(região, retângulo) e CGSPointInRegion(região, ponto): o segundo argumento dentro do primeiro */
bool CGSRegionInRegion(const void *a, const void *b) { return rg_contains(a, b); }
bool CGSRegionIntersectsRegion(const void *a, const void *b) { return rg_intersects(a, b); }
bool CGSRegionIntersectsRect(const void *r, const CGRect *k) { return k && CGRegionIntersectsRect(r, *k); }
bool CGSPointInRegion(const void *r, const CGPoint *p) { return p && rg_has_point(r, *p); }
bool CGSRectInRegion(const void *r, const CGRect *k) { return k && CGRegionContainsRect(r, *k); }
