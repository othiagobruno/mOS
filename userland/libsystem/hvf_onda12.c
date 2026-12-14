/*
 * mOS libSystem — libhvf (/usr/lib/libhvf.dylib do macOS, <hvf/Scaler.h>): o rasterizador de contornos das fontes HVF
 * (Hierarchical Variation Fonts), que lê as tabelas 'hvgl' e 'hvpm' e entrega os caminhos de cada parte a um contexto
 * de renderização (HVFRenderContext).
 *
 * Formato: o 'hvgl' e o 'hvpm' do TrueType Reference Manual da Apple (Chap6hvgl/Chap6hvpm). O que o manual não diz foi
 * medido no macOS 27.2 contra a libhvf do sistema (tabela 'hvgl' do PingFangUI.ttc, 70047 partes, e tabelas
 * sintéticas), com o mesmo resultado em 1e-6 nos 12 mil glifos sorteados com eixos aleatórios:
 *  - forma: coordenadas = vetor mestre + |v| × coluna do extremo (negativo se v < 0, positivo se v > 0), sem limitar v;
 *    segmento curva: o ponto na curva fica na fração t (limitada a [0, 1]) entre o ponto de controle anterior e o
 *    seguinte; tangente (tipos 2, 3 e 4): o ponto guardado é projetado nessa mesma reta, também limitado ao segmento;
 *    canto: o ponto guardado. Caminho com menos de 3 segmentos não sai.
 *  - composto: valores de eixo da árvore = mestre + Σ |v| × coluna (lineares, sem limite); a transformação de cada
 *    linha é a composição (mestre) ∘ M(coluna 0) ∘ M(coluna 1) ∘ ..., onde M é o movimento rígido do extremo feito
 *    pela fração f: rotação de f×θ em torno do pivô c com (I − R(θ))c = d (sem rotação, a translação f×d). As
 *    contribuições de um composto valem para toda a sua árvore (linhas em profundidade) e são aplicadas de cima para
 *    baixo, por fora do que o nó já tem: T(nó) = contribuição ∘ T(nó).
 *  - os parâmetros do nó são a entrada da próxima renderização (a API C não preserva a entrada: renderizar de novo
 *    soma as contribuições outra vez, como no macOS).
 *  - o 'hvpm' troca a parte carregada (raiz e subpartes), e BeginPart/EndPart dizem o número pedido.
 *  - ações: Stop em qualquer instrução menos EndPart encerra com -1; Skip em BeginPart pula a parte (sai EndPart),
 *    em AddPoint/AddQuad abandona o caminho (sai EndPath sem ClosePath).
 * Código próprio; só os nomes e as assinaturas vêm do SDK. MOS_HOST_TEST compila no host para comparar com a libhvf.
 */
#ifdef MOS_HOST_TEST
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#else
typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int uint32_t;
typedef unsigned long long uint64_t;
typedef int int32_t;
typedef unsigned long size_t;
void *malloc(size_t n);
void *calloc(size_t a, size_t b);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
double sin(double), cos(double), fabs(double);
#endif

/* ------------------------------------------------------------------ tipos públicos (<hvf/Types.h>, RenderContext.h) */
typedef size_t HVFPartIndex;
typedef double HVFXYCoord;
typedef double HVFAxisValue;
typedef struct { uint16_t major, minor; } HVFTableVersion;
typedef struct { uint16_t major, minor, patch; } HVFLibraryVersion;
typedef struct HVFPartRenderer HVFPartRenderer;
enum { IBeginPart, IBeginPath, IAddPoint, IAddLine, IAddQuad, IAddCubic, IClosePath, IEndPath, IEndPart, IStop };
enum { AContinue, ASkip, AStop };
typedef union {
    struct { HVFPartIndex partId; } partInfo;
    struct { HVFXYCoord x, y; } point;
    struct { struct { HVFXYCoord x, y; } offpt, onpt; } addQuad;
    double raw[6];
} hvf_param_t;
typedef int (*hvf_ctx_t)(int, const hvf_param_t *, void *);

/* ------------------------------------------------------------------ leitura da tabela */
#define HVF_MAGICO 0x68766631u   /* 'hvf1' */
#define HVF_PROF_MAX 64

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static float rdf(const uint8_t *p) { float f; memcpy(&f, p, 4); return f; }
static double rdd(const uint8_t *p) { double d; memcpy(&d, p, 8); return d; }

/* parte decodificada (ponteiros para dentro da tabela) */
typedef struct {
    uint8_t composto;
    uint16_t eixos;
    /* forma */
    uint16_t ncaminhos, nseg;
    const uint8_t *tamanhos, *tipos, *mestre, *delta;
    /* composto */
    uint16_t nsub, tpartes, teixos;
    uint16_t nmav, neav, nmt, nmr, net, ner;
    const uint8_t *sub, *cs, *mri, *eri, *mav, *eav, *mt, *et, *eti, *mti, *mr, *er, *eri2, *mri2;
} hvf_parte_t;

typedef struct hvf_cache_s { uint32_t idx; int ok; hvf_parte_t p; struct hvf_cache_s *prox; } hvf_cache_t;
#define HVF_BALDES 256

typedef struct hvf_no_s {
    uint32_t pedido;            /* número da parte pedido (o que BeginPart diz) */
    uint16_t neixos, nfilhos;
    double *eixos;
    double th, tx, ty;          /* transformação do nó: p -> R(th)p + t */
    struct hvf_no_s *filhos;
} hvf_no_t;

typedef struct {
    uint32_t magico;
    const uint8_t *t;
    size_t tlen;
    const uint8_t *pm;
    size_t pmlen;
    uint32_t npartes, nglifos, pio;
    int tem;                    /* uma parte escolhida */
    hvf_no_t raiz;
    hvf_cache_t **baldes;
} hvf_r_t;

size_t HVF_part_renderer_storage_size(void) { return (sizeof(hvf_r_t) + 7) & ~(size_t)7; }

/* o 'hvpm': id dentro de [início, fim] vira id − início + destino */
static uint32_t hvf_mapeia(const hvf_r_t *r, uint32_t id) {
    if (!r->pm || r->pmlen < 12) return id;
    uint32_t off = rd32(r->pm + 4);
    if (off + 4 > r->pmlen) return id;
    uint32_t n = rd32(r->pm + off);
    const uint8_t *q = r->pm + off + 4;
    if ((size_t)n * 12 > r->pmlen - off - 4) return id;
    uint32_t lo = 0, hi = n;
    while (lo < hi) {           /* faixas em ordem crescente de início, sem sobreposição */
        uint32_t m = (lo + hi) / 2, a = rd32(q + 12 * m), b = rd32(q + 12 * m + 4);
        if (id < a) hi = m;
        else if (id > b) lo = m + 1;
        else return id - a + rd32(q + 12 * m + 8);
    }
    return id;
}

#define DENTRO(p, n) ((p) >= base && (size_t)((p) - base) + (size_t)(n) <= tam)
static int hvf_decodifica(const hvf_r_t *r, uint32_t idx, hvf_parte_t *P) {
    if (idx >= r->npartes) return -1;
    const uint8_t *ix = r->t + r->pio;
    uint32_t a = rd32(ix + 4 * idx), b = rd32(ix + 4 * idx + 4);
    if (b < a || (size_t)r->pio + b > r->tlen || b - a < 2) return -1;
    const uint8_t *base = ix + a;
    size_t tam = b - a;
    memset(P, 0, sizeof *P);
    uint16_t fl = rd16(base);
    if (!(fl & 1)) {
        if (tam < 8) return -1;
        P->eixos = rd16(base + 2); P->ncaminhos = rd16(base + 4); P->nseg = rd16(base + 6);
        const uint8_t *q = base + 8;
        if (!DENTRO(q, 2u * P->ncaminhos)) return -1;
        P->tamanhos = q; q += 2 * P->ncaminhos;
        uint32_t soma = 0;
        for (uint16_t k = 0; k < P->ncaminhos; k++) soma += rd16(P->tamanhos + 2 * k);
        if (soma != P->nseg) return -1;
        if (!DENTRO(q, P->nseg)) return -1;
        P->tipos = q; q += P->nseg;
        while ((size_t)(q - r->t) & 7) q++;              /* Float64 relativo à tabela */
        size_t nm = 32u * P->nseg, nd = nm * 2u * P->eixos;
        if (!DENTRO(q, nm + nd)) return -1;
        P->mestre = q; P->delta = q + nm;
        return 0;
    }
    if (tam < 36) return -1;
    P->composto = 1;
    P->eixos = rd16(base + 2); P->nsub = rd16(base + 4); P->tpartes = rd16(base + 6); P->teixos = rd16(base + 8);
    P->nmav = rd16(base + 12); P->neav = rd16(base + 14); P->nmt = rd16(base + 16); P->nmr = rd16(base + 18);
    P->net = rd16(base + 20); P->ner = rd16(base + 22);
    size_t osub = 4u * rd16(base + 24), ocs = 4u * rd16(base + 26), omad = 4u * rd16(base + 28),
           oead = 4u * rd16(base + 30), otr = 4u * rd16(base + 32), orot = 4u * rd16(base + 34);
    uint32_t ncol = 2u * P->eixos;
    if (osub + 8u * P->nsub > tam) return -1;
    P->sub = base + osub;
    if (ocs + 2u * (ncol + 1 + P->nmav + P->neav) > tam) return -1;
    P->cs = base + ocs; P->mri = P->cs + 2 * (ncol + 1); P->eri = P->mri + 2 * P->nmav;
    if (omad + 4u * P->nmav > tam || oead + 4u * P->neav > tam) return -1;
    P->mav = base + omad; P->eav = base + oead;
    if (otr + 8u * P->nmt + 12u * P->net + 2u * P->nmt > tam) return -1;
    P->mt = base + otr; P->et = P->mt + 8 * P->nmt; P->eti = P->et + 8 * P->net; P->mti = P->eti + 4 * P->net;
    if (orot + 4u * P->nmr + 8u * P->ner + 2u * P->nmr > tam) return -1;
    P->mr = base + orot; P->er = P->mr + 4 * P->nmr; P->eri2 = P->er + 4 * P->ner; P->mri2 = P->eri2 + 4 * P->ner;
    /* índices dentro das linhas da árvore */
    if (rd16(P->cs + 2 * ncol) != P->neav) return -1;
    for (uint32_t c = 0; c < ncol; c++) if (rd16(P->cs + 2 * c) > rd16(P->cs + 2 * c + 2)) return -1;
    uint32_t la = P->teixos >= P->eixos ? (uint32_t)(P->teixos - P->eixos) : 0, lp = P->tpartes ? P->tpartes - 1u : 0;
    if (P->teixos < P->eixos || !P->tpartes) return -1;
    for (uint16_t k = 0; k < P->nmav; k++) if (rd16(P->mri + 2 * k) >= la) return -1;
    for (uint16_t k = 0; k < P->neav; k++) if (rd16(P->eri + 2 * k) >= la) return -1;
    for (uint16_t k = 0; k < P->nmt; k++) if (rd16(P->mti + 2 * k) >= lp) return -1;
    for (uint16_t k = 0; k < P->nmr; k++) if (rd16(P->mri2 + 2 * k) >= lp) return -1;
    for (uint16_t k = 0; k < P->net; k++) if (rd16(P->eti + 4 * k) >= lp || rd16(P->eti + 4 * k + 2) >= ncol) return -1;
    for (uint16_t k = 0; k < P->ner; k++) if (rd16(P->eri2 + 4 * k) >= lp || rd16(P->eri2 + 4 * k + 2) >= ncol) return -1;
    return 0;
}

static const hvf_parte_t *hvf_parte(hvf_r_t *r, uint32_t idx) {
    if (!r->baldes) {
        r->baldes = (hvf_cache_t **)calloc(HVF_BALDES, sizeof(hvf_cache_t *));
        if (!r->baldes) return 0;
    }
    hvf_cache_t **b = &r->baldes[idx % HVF_BALDES];
    for (hvf_cache_t *c = *b; c; c = c->prox) if (c->idx == idx) return c->ok ? &c->p : 0;
    hvf_cache_t *c = (hvf_cache_t *)malloc(sizeof *c);
    if (!c) return 0;
    c->idx = idx;
    c->ok = hvf_decodifica(r, idx, &c->p) == 0;
    c->prox = *b; *b = c;
    return c->ok ? &c->p : 0;
}

static void hvf_limpa_cache(hvf_r_t *r) {
    if (!r->baldes) return;
    for (int i = 0; i < HVF_BALDES; i++) {
        hvf_cache_t *c = r->baldes[i];
        while (c) { hvf_cache_t *n = c->prox; free(c); c = n; }
    }
    free(r->baldes);
    r->baldes = 0;
}

/* ------------------------------------------------------------------ árvore de parâmetros */
static void hvf_solta_no(hvf_no_t *n) {
    for (uint16_t k = 0; k < n->nfilhos; k++) hvf_solta_no(&n->filhos[k]);
    free(n->filhos); free(n->eixos);
    memset(n, 0, sizeof *n);
}

/* monta o nó e a subárvore; confere os totais da árvore do composto (partes e eixos) */
static int hvf_monta(hvf_r_t *r, hvf_no_t *n, uint32_t pedido, int prof, uint32_t *tp, uint32_t *ta) {
    memset(n, 0, sizeof *n);
    n->pedido = pedido;
    if (prof > HVF_PROF_MAX) return -1;
    const hvf_parte_t *P = hvf_parte(r, hvf_mapeia(r, pedido));
    if (!P) return -1;
    n->neixos = P->eixos;
    if (n->neixos && !(n->eixos = (double *)calloc(n->neixos, sizeof(double)))) return -1;
    *tp = 1; *ta = P->eixos;
    if (!P->composto) return 0;
    uint16_t nsub = P->nsub;
    const uint8_t *sub = P->sub;
    uint16_t tpartes = P->tpartes, teixos = P->teixos;
    if (nsub && !(n->filhos = (hvf_no_t *)calloc(nsub, sizeof(hvf_no_t)))) return -1;
    n->nfilhos = nsub;
    uint32_t sp = 1, sa = n->neixos;
    for (uint16_t k = 0; k < nsub; k++) {
        uint32_t cp = 0, ca = 0;
        uint32_t idx = rd32(sub + 8 * k);
        uint16_t po = rd16(sub + 8 * k + 4), ao = rd16(sub + 8 * k + 6);
        if (hvf_monta(r, &n->filhos[k], idx, prof + 1, &cp, &ca)) return -1;
        if ((uint32_t)po + cp > tpartes - 1u || (uint32_t)ao + ca > (uint32_t)(teixos - n->neixos)) return -1;
        sp += cp; sa += ca;
    }
    if (sp != tpartes || sa != teixos) return -1;
    *tp = sp; *ta = sa;
    return 0;
}

/* ------------------------------------------------------------------ transformações rígidas */
typedef struct { double th, x, y; } hvf_xf_t;
static hvf_xf_t hvf_comp(hvf_xf_t a, hvf_xf_t b) {     /* a ∘ b */
    double c = cos(a.th), s = sin(a.th);
    hvf_xf_t o = { a.th + b.th, c * b.x - s * b.y + a.x, s * b.x + c * b.y + a.y };
    return o;
}
/* o movimento do extremo na fração f: rotação f·th em torno do pivô que leva a translação d em th */
static hvf_xf_t hvf_piv(double f, double th, double dx, double dy) {
    hvf_xf_t o = { 0, f * dx, f * dy };
    if (fabs(th) < 1e-12) return o;
    double s = sin(th), c = cos(th), a = s / th, b = (1 - c) / th, det = a * a + b * b;
    double ux = (a * dx + b * dy) / det, uy = (-b * dx + a * dy) / det;     /* V(th)⁻¹ d */
    double ft = f * th, s2 = sin(ft), c2 = cos(ft), a2 = s2 / ft, b2 = (1 - c2) / ft;
    ux *= f; uy *= f;
    o.th = ft; o.x = a2 * ux - b2 * uy; o.y = b2 * ux + a2 * uy;          /* V(f·th)(f·u) */
    return o;
}
static double hvf_fator(const double *v, uint16_t n, uint32_t col) {
    uint32_t a = col / 2;
    double x = a < n ? v[a] : 0;
    if (col & 1) return x > 0 ? x : 0;
    return x < 0 ? -x : 0;
}

/* aplica as contribuições do composto P (eixos v) à subárvore de n: A denso (linhas de eixo), X denso (linhas de parte) */
static void hvf_desce(hvf_no_t *n, const hvf_parte_t *P, hvf_r_t *r, const double *A, const hvf_xf_t *X,
                      uint32_t pbase, uint32_t abase) {
    for (uint16_t k = 0; k < n->nfilhos; k++) {
        hvf_no_t *f = &n->filhos[k];
        uint32_t pr = pbase + rd16(P->sub + 8 * k + 4), ar = abase + rd16(P->sub + 8 * k + 6);
        for (uint16_t j = 0; j < f->neixos; j++) f->eixos[j] += A[ar + j];
        hvf_xf_t t = { f->th, f->tx, f->ty };
        t = hvf_comp(X[pr], t);
        f->th = t.th; f->tx = t.x; f->ty = t.y;
        if (f->nfilhos) {
            const hvf_parte_t *Q = hvf_parte(r, hvf_mapeia(r, f->pedido));
            if (Q && Q->composto) hvf_desce(f, Q, r, A, X, pr + 1, ar + f->neixos);
        }
    }
}

static int hvf_contribui(hvf_r_t *r, hvf_no_t *n, const hvf_parte_t *P) {
    uint32_t la = P->teixos - P->eixos, lp = P->tpartes - 1u, ncol = 2u * P->eixos;
    double *A = (double *)calloc(la ? la : 1, sizeof(double));
    hvf_xf_t *X = (hvf_xf_t *)calloc(lp ? lp : 1, sizeof(hvf_xf_t));
    if (!A || !X) { free(A); free(X); return -1; }
    for (uint16_t k = 0; k < P->nmav; k++) A[rd16(P->mri + 2 * k)] += rdf(P->mav + 4 * k);
    for (uint32_t c = 0; c < ncol; c++) {
        double f = hvf_fator(n->eixos, n->neixos, c);
        if (f == 0) continue;
        for (uint32_t k = rd16(P->cs + 2 * c); k < rd16(P->cs + 2 * c + 2); k++)
            A[rd16(P->eri + 2 * k)] += f * rdf(P->eav + 4 * k);
    }
    for (uint16_t k = 0; k < P->nmt; k++) {
        uint16_t lin = rd16(P->mti + 2 * k);
        X[lin].x = rdf(P->mt + 8 * k); X[lin].y = rdf(P->mt + 8 * k + 4);
    }
    for (uint16_t k = 0; k < P->nmr; k++) X[rd16(P->mri2 + 2 * k)].th = rdf(P->mr + 4 * k);
    /* extremos: as duas listas ordenadas por (linha, coluna), compostas em ordem de coluna */
    uint32_t i = 0, j = 0;
    while (i < P->net || j < P->ner) {
        uint32_t ki = i < P->net ? (uint32_t)rd16(P->eti + 4 * i) << 16 | rd16(P->eti + 4 * i + 2) : 0xffffffffu;
        uint32_t kj = j < P->ner ? (uint32_t)rd16(P->eri2 + 4 * j) << 16 | rd16(P->eri2 + 4 * j + 2) : 0xffffffffu;
        uint32_t chave = ki < kj ? ki : kj;
        double th = 0, dx = 0, dy = 0;
        if (ki == chave) { dx = rdf(P->et + 8 * i); dy = rdf(P->et + 8 * i + 4); i++; }
        if (kj == chave) { th = rdf(P->er + 4 * j); j++; }
        uint32_t lin = chave >> 16, col = chave & 0xffff;
        double f = hvf_fator(n->eixos, n->neixos, col);
        if (f != 0) X[lin] = hvf_comp(X[lin], hvf_piv(f, th, dx, dy));
    }
    hvf_desce(n, P, r, A, X, 0, 0);
    free(A); free(X);
    return 0;
}

/* ------------------------------------------------------------------ renderização */
typedef struct { hvf_ctx_t ctx; void *ud; } hvf_saida_t;
static int hvf_emite(hvf_saida_t *s, int ins, const hvf_param_t *p) { return s->ctx(ins, p, s->ud); }

static void hvf_aplica(hvf_xf_t t, double x, double y, double *ox, double *oy) {
    double c = cos(t.th), s = sin(t.th);
    *ox = c * x - s * y + t.x;
    *oy = s * x + c * y + t.y;
}

static int hvf_forma(hvf_no_t *n, const hvf_parte_t *P, hvf_xf_t t, hvf_saida_t *s) {
    uint32_t nv = 4u * P->nseg;
    double *m = (double *)malloc((nv ? nv : 1) * sizeof(double));
    double *px = (double *)malloc((P->nseg ? P->nseg : 1) * 4 * sizeof(double));
    if (!m || !px) { free(m); free(px); return -1; }
    for (uint32_t k = 0; k < nv; k++) m[k] = rdd(P->mestre + 8 * k);
    for (uint16_t a = 0; a < P->eixos; a++) {
        double v = a < n->neixos ? n->eixos[a] : 0;
        if (v == 0) continue;
        uint32_t col = v < 0 ? 2u * a : 2u * a + 1;
        double f = v < 0 ? -v : v;
        const uint8_t *d = P->delta + (size_t)8 * nv * col;
        for (uint32_t k = 0; k < nv; k++) m[k] += f * rdd(d + 8 * k);
    }
    int rc = 0;
    uint32_t base = 0;
    for (uint16_t c = 0; c < P->ncaminhos && !rc; c++) {
        uint32_t ns = rd16(P->tamanhos + 2 * c);
        if (ns >= 3) {
            double *on = px, *off = px + 2 * ns;
            for (uint32_t k = 0; k < ns; k++) {
                const double *sg = m + 4 * (base + k), *ant = m + 4 * (base + (k + ns - 1) % ns);
                double ax = ant[2], ay = ant[3], ox = sg[2], oy = sg[3], x = sg[0], y = sg[1];
                uint8_t tipo = P->tipos[base + k];
                if (tipo == 0 || tipo >= 2) {
                    double u;
                    if (tipo == 0) u = x;
                    else {
                        double dx = ox - ax, dy = oy - ay, d2 = dx * dx + dy * dy;
                        u = d2 > 0 ? ((x - ax) * dx + (y - ay) * dy) / d2 : 0;
                    }
                    if (u < 0) u = 0;
                    if (u > 1) u = 1;
                    x = ax + u * (ox - ax); y = ay + u * (oy - ay);
                }
                hvf_aplica(t, x, y, &on[2 * k], &on[2 * k + 1]);
                hvf_aplica(t, ox, oy, &off[2 * k], &off[2 * k + 1]);
            }
            hvf_param_t p;
            memset(&p, 0, sizeof p);
            int a = hvf_emite(s, IBeginPath, &p);
            if (a == AStop) { rc = -1; break; }
            p.point.x = on[0]; p.point.y = on[1];
            a = hvf_emite(s, IAddPoint, &p);
            if (a == AStop) { rc = -1; break; }
            int abandona = a == ASkip;
            for (uint32_t k = 0; k < ns && !abandona; k++) {
                uint32_t k2 = (k + 1) % ns;
                p.addQuad.offpt.x = off[2 * k]; p.addQuad.offpt.y = off[2 * k + 1];
                p.addQuad.onpt.x = on[2 * k2]; p.addQuad.onpt.y = on[2 * k2 + 1];
                a = hvf_emite(s, IAddQuad, &p);
                if (a == AStop) { rc = -1; break; }
                if (a == ASkip) abandona = 1;
            }
            if (rc) break;
            if (!abandona) {
                memset(&p, 0, sizeof p);
                if (hvf_emite(s, IClosePath, &p) == AStop) { rc = -1; break; }
            }
            memset(&p, 0, sizeof p);
            if (hvf_emite(s, IEndPath, &p) == AStop) { rc = -1; break; }
        }
        base += ns;
    }
    free(m); free(px);
    return rc;
}

static int hvf_rende_no(hvf_r_t *r, hvf_no_t *n, hvf_xf_t pai, hvf_saida_t *s, int prof) {
    if (prof > HVF_PROF_MAX) return -1;
    hvf_param_t p;
    memset(&p, 0, sizeof p);
    p.partInfo.partId = n->pedido;
    int a = hvf_emite(s, IBeginPart, &p);
    if (a == AStop) return -1;
    if (a != ASkip) {
        const hvf_parte_t *P = hvf_parte(r, hvf_mapeia(r, n->pedido));
        if (!P) return -1;
        hvf_xf_t me = { n->th, n->tx, n->ty };
        hvf_xf_t t = hvf_comp(pai, me);
        if (!P->composto) {
            if (hvf_forma(n, P, t, s)) return -1;
        } else {
            if (hvf_contribui(r, n, P)) return -1;
            for (uint16_t k = 0; k < n->nfilhos; k++)
                if (hvf_rende_no(r, &n->filhos[k], t, s, prof + 1)) return -1;
        }
    }
    memset(&p, 0, sizeof p);
    p.partInfo.partId = n->pedido;
    hvf_emite(s, IEndPart, &p);     /* a ação de EndPart não para a renderização */
    return 0;
}

/* ------------------------------------------------------------------ API C */
static hvf_r_t *hvf_r(HVFPartRenderer *x) {
    hvf_r_t *r = (hvf_r_t *)x;
    return r && r->magico == HVF_MAGICO ? r : 0;
}

int HVF_open_part_renderer(const void *hvgl, size_t hvglSize, const void *hvpm, size_t hvpmSize, void *storage,
                           size_t storageSize) {
    if (!hvgl || !storage || storageSize < HVF_part_renderer_storage_size()) return -1;
    if (((size_t)hvgl & 7) || ((size_t)storage & 7) || hvglSize < 24) return -1;
    const uint8_t *t = (const uint8_t *)hvgl;
    if (rd16(t) != 3 || rd16(t + 2) != 1) return -1;           /* versão 3.1 */
    uint32_t np = rd32(t + 8), pio = rd32(t + 12), ng = rd32(t + 16);
    if ((pio & 7) || ng > np || (size_t)pio + 4u * ((size_t)np + 1) > hvglSize) return -1;
    if ((size_t)pio + rd32(t + pio + 4u * np) > hvglSize) return -1;
    if (hvpm && hvpmSize) {
        const uint8_t *m = (const uint8_t *)hvpm;
        if (hvpmSize < 12 || rd16(m) != 1) return -1;
        uint32_t off = rd32(m + 4);
        if ((size_t)off + 4 > hvpmSize || (size_t)rd32(m + off) * 12 > hvpmSize - off - 4) return -1;
    }
    hvf_r_t *r = (hvf_r_t *)storage;
    memset(r, 0, sizeof *r);
    r->magico = HVF_MAGICO;
    r->t = t; r->tlen = hvglSize;
    r->pm = hvpm && hvpmSize ? (const uint8_t *)hvpm : 0; r->pmlen = r->pm ? hvpmSize : 0;
    r->npartes = np; r->nglifos = ng; r->pio = pio;
    return 0;
}

HVFTableVersion HVF_table_version(HVFPartRenderer *renderer) {
    (void)renderer;
    HVFTableVersion v = { 3, 1 };        /* a versão do 'hvgl' que este rasterizador lê */
    return v;
}

HVFLibraryVersion HVF_library_version(void) {
    HVFLibraryVersion v = { 1, 1, 0 };   /* a mesma da libhvf do macOS 27.2 */
    return v;
}

HVFPartIndex HVF_part_count(HVFPartRenderer *renderer) {
    hvf_r_t *r = hvf_r(renderer);
    return r ? r->npartes : 0;
}

uint32_t HVF_glyph_count(HVFPartRenderer *renderer) {
    hvf_r_t *r = hvf_r(renderer);
    return r ? r->nglifos : 0;
}

int HVF_set_render_part(HVFPartRenderer *renderer, HVFPartIndex partIndex) {
    hvf_r_t *r = hvf_r(renderer);
    if (!r) return -1;
    if (r->tem) { hvf_solta_no(&r->raiz); r->tem = 0; }
    if (partIndex >= r->npartes) return -1;
    uint32_t tp, ta;
    if (hvf_monta(r, &r->raiz, (uint32_t)partIndex, 0, &tp, &ta)) { hvf_solta_no(&r->raiz); return -1; }
    r->tem = 1;
    return 0;
}

int HVF_render_part_axis_count(HVFPartRenderer *renderer) {
    hvf_r_t *r = hvf_r(renderer);
    return r && r->tem ? r->raiz.neixos : -1;
}

int HVF_set_axis_value(HVFPartRenderer *renderer, int axis, HVFAxisValue value) {
    hvf_r_t *r = hvf_r(renderer);
    if (!r) return -1;
    /* eixo fora da parte: o macOS aceita e não muda nada */
    if (r->tem && axis >= 0 && axis < r->raiz.neixos) r->raiz.eixos[axis] = value;
    return 0;
}

int HVF_render_current_part(HVFPartRenderer *renderer, int (*context)(int, const void *, void *), void *caller_data) {
    hvf_r_t *r = hvf_r(renderer);
    if (!r || !r->tem || !context) return -1;
    hvf_saida_t s = { (hvf_ctx_t)context, caller_data };
    hvf_xf_t id = { 0, 0, 0 };
    return hvf_rende_no(r, &r->raiz, id, &s, 0);
}

int HVF_clear_part_cache(HVFPartRenderer *renderer) {
    hvf_r_t *r = hvf_r(renderer);
    if (!r) return -1;
    hvf_limpa_cache(r);
    return 0;
}

int HVF_close_part_renderer(HVFPartRenderer *renderer) {
    hvf_r_t *r = hvf_r(renderer);
    if (!r) return -1;
    if (r->tem) hvf_solta_no(&r->raiz);
    hvf_limpa_cache(r);
    memset(r, 0, sizeof *r);
    return 0;
}
