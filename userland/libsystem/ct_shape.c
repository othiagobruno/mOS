/*
 * mOS Core Text — substituição e kerning OpenType sobre um vetor de glifos, em C puro. É o motor das SPI
 * CTFontTransformGlyphsWithLanguage e CTFontShapeGlyphs (coretext_spi.inc), e roda igual no teste de host
 * (tools/ct_shape_host.c, contra a saída do CoreText do macOS nas mesmas fontes).
 *
 * GSUB: script preferido (ou 'latn', 'DFLT', o primeiro), LangSys padrão e a feature obrigatória; as lookups das
 * features pedidas são aplicadas na ordem da LookupList, cada uma no vetor inteiro. Tipos: 1 (simples, formatos 1 e 2),
 * 4 (ligadura), 5 (contexto, formatos 1 a 3), 6 (contexto encadeado, formatos 1 a 3) e 7 (extensão). Não feitos: 2
 * (múltipla) e 3 (alternada), que mudam a contagem ou pedem escolha, e 8 (encadeado reverso).
 * GPOS: feature 'kern', tipo 2 (pares, formatos 1 e 2) e 9 (extensão); só o XAdvance entra (o chamador não tem
 * origens). Sem GPOS com 'kern', a tabela 'kern' antiga (versão 0, subtabelas horizontais de formato 0).
 * LookupFlag: IgnoreBaseGlyphs/IgnoreLigatures/IgnoreMarks pelas classes do GDEF, MarkAttachmentType e
 * UseMarkFilteringSet. A contagem de glifos nunca muda: componentes de ligadura viram CTS_DELETED, como no macOS.
 */
#ifdef CT_SHAPE_HOST
#include <stdlib.h>
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
#else
#include "sys.h"
#include "libc.h"
#endif
#include "ct_shape.h"

typedef struct {
    const u8 *t; long n;               /* GSUB ou GPOS */
    const u8 *gd; long ngd;            /* GDEF */
    long ll;                           /* LookupList */
    u16 *g; long len;
    int *dx;                           /* GPOS: ajustes de avanço */
    int gpos;
    /* só no cts_shape: */
    long cap;                          /* GSUB: espaço do vetor (a substituição múltipla cresce até aqui) */
    long *cl;                          /* caractere de origem de cada glifo (anda junto com g) */
    u8 *mk;                            /* forma posicional de cada glifo (CTS_FORM_*), anda junto com g */
    int *ox, *oy;                      /* GPOS: deslocamentos (XPlacement/YPlacement e âncoras) */
    long *att;                         /* GPOS: glifo ao qual a marca se prende (-1 = nenhum) */
} sh_t;

static unsigned r16(const u8 *t, long n, long o) { return (o >= 0 && o + 2 <= n) ? (unsigned)(t[o] << 8 | t[o + 1]) : 0; }
static u32 r32(const u8 *t, long n, long o) {
    return (o >= 0 && o + 4 <= n) ? ((u32)t[o] << 24 | (u32)t[o + 1] << 16 | (u32)t[o + 2] << 8 | t[o + 3]) : 0;
}
#define R16(o) r16(s->t, s->n, (o))

/* índice de cobertura do glifo, ou -1 */
static long cov_at(const u8 *t, long n, long o, unsigned g) {
    unsigned fmt = r16(t, n, o);
    long lo = 0, hi;
    if (fmt == 1) {
        hi = (long)r16(t, n, o + 2) - 1;
        while (lo <= hi) {
            long m = (lo + hi) / 2;
            unsigned v = r16(t, n, o + 4 + 2 * m);
            if (v == g) return m;
            if (v < g) lo = m + 1; else hi = m - 1;
        }
    } else if (fmt == 2) {
        hi = (long)r16(t, n, o + 2) - 1;
        while (lo <= hi) {
            long m = (lo + hi) / 2, r = o + 4 + 6 * m;
            unsigned a = r16(t, n, r), b = r16(t, n, r + 2);
            if (g < a) hi = m - 1;
            else if (g > b) lo = m + 1;
            else return (long)r16(t, n, r + 4) + (long)(g - a);
        }
    }
    return -1;
}
static unsigned class_at(const u8 *t, long n, long o, unsigned g) {
    unsigned fmt;
    if (o <= 0) return 0;
    fmt = r16(t, n, o);
    if (fmt == 1) {
        unsigned a = r16(t, n, o + 2), c = r16(t, n, o + 4);
        return (g >= a && g < a + c) ? r16(t, n, o + 6 + 2 * (long)(g - a)) : 0;
    }
    if (fmt == 2) {
        long lo = 0, hi = (long)r16(t, n, o + 2) - 1;
        while (lo <= hi) {
            long m = (lo + hi) / 2, r = o + 4 + 6 * m;
            unsigned a = r16(t, n, r), b = r16(t, n, r + 2);
            if (g < a) hi = m - 1;
            else if (g > b) lo = m + 1;
            else return r16(t, n, r + 4);
        }
    }
    return 0;
}

/* ---------------------------------------------------------------- GDEF e LookupFlag */
static unsigned gdef_class(const sh_t *s, unsigned g) {
    long o = s->gd ? (long)r16(s->gd, s->ngd, 4) : 0;
    return o ? class_at(s->gd, s->ngd, o, g) : 0;
}
static int skipped(const sh_t *s, unsigned flag, long mfs, unsigned g) {
    if (g == CTS_DELETED) return 1;
    if (!s->gd || !(flag & 0xFF1E)) return 0;
    unsigned c = gdef_class(s, g);
    if ((flag & 2) && c == 1) return 1;
    if ((flag & 4) && c == 2) return 1;
    if ((flag & 8) && c == 3) return 1;
    if (c == 3) {
        if (flag & 0x10) {
            long mg = r16(s->gd, s->ngd, 0) == 1 && r16(s->gd, s->ngd, 2) >= 2 ? (long)r16(s->gd, s->ngd, 12) : 0;
            if (mg && mfs >= 0 && mfs < (long)r16(s->gd, s->ngd, mg + 2)) {
                long co = mg + (long)r32(s->gd, s->ngd, mg + 4 + 4 * mfs);
                if (cov_at(s->gd, s->ngd, co, g) < 0) return 1;
            }
        } else if (flag >> 8) {
            long ma = (long)r16(s->gd, s->ngd, 10);
            if (ma && class_at(s->gd, s->ngd, ma, g) != (flag >> 8)) return 1;
        }
    }
    return 0;
}
static long next_pos(const sh_t *s, unsigned flag, long mfs, long i) {
    for (i++; i < s->len; i++) if (!skipped(s, flag, mfs, s->g[i])) return i;
    return -1;
}
static long prev_pos(const sh_t *s, unsigned flag, long mfs, long i) {
    for (i--; i >= 0; i--) if (!skipped(s, flag, mfs, s->g[i])) return i;
    return -1;
}

/* ---------------------------------------------------------------- lookups */
static long lookup_off(const sh_t *s, unsigned li) {
    if (li >= R16(s->ll)) return 0;
    unsigned o = R16(s->ll + 2 + 2 * (long)li);
    return o ? s->ll + o : 0;
}
static long apply_sub(sh_t *s, unsigned type, long so, unsigned flag, long mfs, long i, int depth);

/* aplica a lookup li em i (lookup aninhada de um contexto); devolve a última posição usada ou -1 */
static long apply_lookup_at(sh_t *s, unsigned li, long i, int depth) {
    long lo = lookup_off(s, li);
    if (!lo || depth > 6 || i < 0 || i >= s->len) return -1;
    unsigned type = R16(lo), flag = R16(lo + 2), sc = R16(lo + 4);
    long mfs = (flag & 0x10) ? (long)R16(lo + 6 + 2 * (long)sc) : -1;
    if (skipped(s, flag, mfs, s->g[i])) return -1;
    for (unsigned k = 0; k < sc; k++) {
        long r = apply_sub(s, type, lo + R16(lo + 6 + 2 * (long)k), flag, mfs, i, depth);
        if (r >= 0) return r;
    }
    return -1;
}

/* descrição de uma sequência de um contexto: glifos, classes (classdef) ou coberturas (offsets a partir de base) */
typedef struct { int kind; long arr, cdef, base; } seq_t;
static int seq_ok(const sh_t *s, const seq_t *d, long k, unsigned g) {
    unsigned v = R16(d->arr + 2 * k);
    if (d->kind == 0) return v == g;
    if (d->kind == 1) return class_at(s->t, s->n, d->cdef, g) == v;
    return cov_at(s->t, s->n, d->base + v, g) >= 0;
}
#define MAXSEQ 64
/* entrada de cnt elementos a partir de i; first = o vetor inclui o elemento de i (formato 3) */
static int match_input(const sh_t *s, unsigned flag, long mfs, const seq_t *d, long cnt, int first, long i, long *pos) {
    if (cnt < 1 || cnt > MAXSEQ) return 0;
    if (first && !seq_ok(s, d, 0, s->g[i])) return 0;
    pos[0] = i;
    for (long j = 1; j < cnt; j++) {
        long p = next_pos(s, flag, mfs, pos[j - 1]);
        if (p < 0 || !seq_ok(s, d, first ? j : j - 1, s->g[p])) return 0;
        pos[j] = p;
    }
    return 1;
}
static int match_back(const sh_t *s, unsigned flag, long mfs, const seq_t *d, long cnt, long i) {
    long p = i;
    for (long j = 0; j < cnt; j++) {
        p = prev_pos(s, flag, mfs, p);
        if (p < 0 || !seq_ok(s, d, j, s->g[p])) return 0;
    }
    return 1;
}
static int match_ahead(const sh_t *s, unsigned flag, long mfs, const seq_t *d, long cnt, long last) {
    long p = last;
    for (long j = 0; j < cnt; j++) {
        p = next_pos(s, flag, mfs, p);
        if (p < 0 || !seq_ok(s, d, j, s->g[p])) return 0;
    }
    return 1;
}
/* registros SequenceLookup: cada um aplica uma lookup numa posição da entrada (recalculada depois de cada um, porque
 * uma ligadura aninhada apaga posições) */
static long apply_records(sh_t *s, unsigned flag, long mfs, long i, long cnt, long rec, long nrec, int depth) {
    long pos[MAXSEQ];
    long last = i;
    for (long r = 0; r < nrec; r++) {
        unsigned si = R16(rec + 4 * r), li = R16(rec + 4 * r + 2);
        long np = 1;
        pos[0] = i;
        while (np < cnt) { long p = next_pos(s, flag, mfs, pos[np - 1]); if (p < 0) break; pos[np++] = p; }
        if ((long)si < np) apply_lookup_at(s, li, pos[si], depth + 1);
    }
    /* posição final: o último elemento da entrada depois das trocas */
    for (long j = 1; j < cnt; j++) { long p = next_pos(s, flag, mfs, last); if (p < 0) break; last = p; }
    return last;
}

static long gsub_single(sh_t *s, long so, long i) {
    unsigned fmt = R16(so);
    long c = cov_at(s->t, s->n, so + R16(so + 2), s->g[i]);
    if (c < 0) return -1;
    if (fmt == 1) s->g[i] = (u16)((s->g[i] + (int)(short)R16(so + 4)) & 0xFFFF);
    else if (fmt == 2) { if (c >= (long)R16(so + 4)) return -1; s->g[i] = (u16)R16(so + 6 + 2 * c); }
    else return -1;
    return i;
}
/* substituição múltipla (tipo 2): o glifo vira uma sequência; os novos herdam o caractere e a forma do original.
 * Sem espaço no vetor (cap), não aplica (o chamador de contagem fixa passa cap = n). */
static long gsub_multiple(sh_t *s, long so, long i) {
    long c = cov_at(s->t, s->n, so + R16(so + 2), s->g[i]);
    if (c < 0 || R16(so) != 1 || c >= (long)R16(so + 4)) return -1;
    long sq = so + R16(so + 6 + 2 * c);
    long k = (long)R16(sq);
    if (k < 1) return -1;
    if (k == 1) { s->g[i] = (u16)R16(sq + 2); return i; }
    if (!s->cl || !s->mk || s->len + k - 1 > s->cap) return -1;
    for (long j = s->len - 1; j > i; j--) {
        s->g[j + k - 1] = s->g[j]; s->cl[j + k - 1] = s->cl[j]; s->mk[j + k - 1] = s->mk[j];
    }
    for (long j = 0; j < k; j++) {
        s->g[i + j] = (u16)R16(sq + 2 + 2 * j); s->cl[i + j] = s->cl[i]; s->mk[i + j] = s->mk[i];
    }
    s->len += k - 1;
    return i + k - 1;
}
static long gsub_liga(sh_t *s, long so, unsigned flag, long mfs, long i) {
    long c = cov_at(s->t, s->n, so + R16(so + 2), s->g[i]);
    if (c < 0 || R16(so) != 1 || c >= (long)R16(so + 4)) return -1;
    long ls = so + R16(so + 6 + 2 * c);
    unsigned nl = R16(ls);
    for (unsigned k = 0; k < nl; k++) {
        long lo = ls + R16(ls + 2 + 2 * (long)k), pos[MAXSEQ];
        unsigned lg = R16(lo), cc = R16(lo + 2), j;
        if (cc < 1 || cc > MAXSEQ) continue;
        pos[0] = i;
        for (j = 1; j < cc; j++) {
            long p = next_pos(s, flag, mfs, pos[j - 1]);
            if (p < 0 || s->g[p] != R16(lo + 4 + 2 * (long)(j - 1))) break;
            pos[j] = p;
        }
        if (j < cc) continue;
        s->g[i] = (u16)lg;
        for (j = 1; j < cc; j++) s->g[pos[j]] = CTS_DELETED;
        return i;
    }
    return -1;
}
/* contexto (5) e contexto encadeado (6), formatos 1 a 3; os mesmos subtipos servem a GSUB e GPOS (7 e 8) */
static long ctx_sub(sh_t *s, int chain, long so, unsigned flag, long mfs, long i, int depth) {
    unsigned fmt = R16(so);
    long pos[MAXSEQ];
    if (fmt == 1 || fmt == 2) {
        long c = cov_at(s->t, s->n, so + R16(so + 2), s->g[i]);
        if (c < 0) return -1;
        long bcd = 0, icd = 0, lcd = 0, setc, sets;
        unsigned idx;
        if (fmt == 1) { setc = R16(so + 4); sets = so + 6; idx = (unsigned)c; }
        else if (!chain) { icd = so + R16(so + 4); setc = R16(so + 6); sets = so + 8; idx = class_at(s->t, s->n, icd, s->g[i]); }
        else {
            bcd = R16(so + 4) ? so + R16(so + 4) : 0; icd = R16(so + 6) ? so + R16(so + 6) : 0;
            lcd = R16(so + 8) ? so + R16(so + 8) : 0; setc = R16(so + 10); sets = so + 12;
            idx = class_at(s->t, s->n, icd, s->g[i]);
        }
        if ((long)idx >= setc || !R16(sets + 2 * (long)idx)) return -1;
        long rs = so + R16(sets + 2 * (long)idx);
        unsigned nr = R16(rs);
        int kind = fmt == 1 ? 0 : 1;
        for (unsigned k = 0; k < nr; k++) {
            long ro = rs + R16(rs + 2 + 2 * (long)k), p = ro;
            seq_t b = {kind, 0, bcd, 0}, in = {kind, 0, icd, 0}, la = {kind, 0, lcd, 0};
            long bc = 0, ic, lc = 0, sc;
            if (chain) { bc = R16(p); b.arr = p + 2; p += 2 + 2 * bc; }
            ic = R16(p);
            if (!chain) { sc = R16(p + 2); in.arr = p + 4; p += 4 + 2 * (ic > 0 ? ic - 1 : 0); }
            else { in.arr = p + 2; p += 2 + 2 * (ic > 0 ? ic - 1 : 0); lc = R16(p); la.arr = p + 2; p += 2 + 2 * lc; sc = R16(p); p += 2; }
            if (!match_input(s, flag, mfs, &in, ic, 0, i, pos)) continue;
            if (chain && (!match_back(s, flag, mfs, &b, bc, i) || !match_ahead(s, flag, mfs, &la, lc, pos[ic - 1]))) continue;
            return apply_records(s, flag, mfs, i, ic, p, sc, depth);
        }
        return -1;
    }
    if (fmt == 3) {
        long p = so + 2, bc = 0, ic, lc = 0, sc;
        seq_t b = {2, 0, 0, so}, in = {2, 0, 0, so}, la = {2, 0, 0, so};
        if (chain) { bc = R16(p); b.arr = p + 2; p += 2 + 2 * bc; }
        ic = R16(p);
        if (!chain) { sc = R16(p + 2); in.arr = p + 4; p += 4 + 2 * ic; }
        else { in.arr = p + 2; p += 2 + 2 * ic; lc = R16(p); la.arr = p + 2; p += 2 + 2 * lc; sc = R16(p); p += 2; }
        if (!match_input(s, flag, mfs, &in, ic, 1, i, pos)) return -1;
        if (chain && (!match_back(s, flag, mfs, &b, bc, i) || !match_ahead(s, flag, mfs, &la, lc, pos[ic - 1]))) return -1;
        return apply_records(s, flag, mfs, i, ic, p, sc, depth);
    }
    return -1;
}

/* GPOS: ValueRecord (XPlacement 0x1, YPlacement 0x2, XAdvance 0x4; YAdvance e as tabelas de dispositivo não entram) */
static int popc(unsigned v) { int c = 0; for (; v; v &= v - 1) c++; return c; }
static int vr_xadv(const sh_t *s, long rec, unsigned vf) { return (vf & 4) ? (int)(short)R16(rec + 2 * popc(vf & 3)) : 0; }
static void vr_apply(sh_t *s, long rec, unsigned vf, long i) {
    s->dx[i] += vr_xadv(s, rec, vf);
    if (s->ox && (vf & 1)) s->ox[i] += (int)(short)R16(rec);
    if (s->oy && (vf & 2)) s->oy[i] += (int)(short)R16(rec + 2 * popc(vf & 1));
}
static long gpos_pair(sh_t *s, long so, unsigned flag, long mfs, long i) {
    unsigned fmt = R16(so), vf1 = R16(so + 4), vf2 = R16(so + 6);
    long c = cov_at(s->t, s->n, so + R16(so + 2), s->g[i]);
    long j = next_pos(s, flag, mfs, i);
    long s1 = 2 * popc(vf1 & 0xFF), s2 = 2 * popc(vf2 & 0xFF);
    if (c < 0 || j < 0) return -1;
    if (fmt == 1) {
        if (c >= (long)R16(so + 8)) return -1;
        long ps = so + R16(so + 10 + 2 * c), rs = 2 + s1 + s2, lo = 0, hi = (long)R16(ps) - 1;
        while (lo <= hi) {
            long m = (lo + hi) / 2, rec = ps + 2 + m * rs;
            unsigned g2 = R16(rec);
            if (g2 == s->g[j]) {
                vr_apply(s, rec + 2, vf1, i);
                vr_apply(s, rec + 2 + s1, vf2, j);
                return vf2 ? j : i;
            }
            if (g2 < s->g[j]) lo = m + 1; else hi = m - 1;
        }
        return -1;
    }
    if (fmt == 2) {
        long cd1 = so + R16(so + 8), cd2 = so + R16(so + 10);
        unsigned n1 = R16(so + 12), n2 = R16(so + 14);
        unsigned c1 = class_at(s->t, s->n, cd1, s->g[i]), c2 = class_at(s->t, s->n, cd2, s->g[j]);
        if (c1 >= n1 || c2 >= n2) return -1;
        long rec = so + 16 + ((long)c1 * n2 + c2) * (s1 + s2);
        vr_apply(s, rec, vf1, i);
        vr_apply(s, rec + s1, vf2, j);
        return vf2 ? j : i;
    }
    return -1;
}

/* posicionamento simples (tipo 1, formatos 1 e 2) */
static long gpos_single(sh_t *s, long so, long i) {
    unsigned fmt = R16(so), vf = R16(so + 4);
    long c = cov_at(s->t, s->n, so + R16(so + 2), s->g[i]);
    if (c < 0) return -1;
    if (fmt == 1) vr_apply(s, so + 6, vf, i);
    else if (fmt == 2) { if (c >= (long)R16(so + 6)) return -1; vr_apply(s, so + 8 + c * 2 * popc(vf & 0xFF), vf, i); }
    else return -1;
    return i;
}
/* âncora (formatos 1 a 3; o ponto de contorno e as tabelas de dispositivo não entram) */
static int anchor(const sh_t *s, long a, int *x, int *y) {
    unsigned fmt = R16(a);
    if (a <= 0 || fmt < 1 || fmt > 3) return 0;
    *x = (int)(short)R16(a + 2);
    *y = (int)(short)R16(a + 4);
    return 1;
}
static int is_mark(const sh_t *s, unsigned g) { return g != CTS_DELETED && gdef_class(s, g) == 3; }
/* marca em i presa ao glifo j: ancora a da base (bx, by) e a da marca (MarkArray, registro c) */
static long attach(sh_t *s, long i, long j, long markarr, long c, int bx, int by) {
    if (c >= (long)R16(markarr)) return -1;
    int mx, my;
    if (!anchor(s, markarr + R16(markarr + 2 + 4 * c + 2), &mx, &my)) return -1;
    s->ox[i] = bx - mx;
    s->oy[i] = by - my;
    s->att[i] = j;
    return i;
}
/* marca-base (4), marca-ligadura (5) e marca-marca (6), formato 1. A base é o glifo anterior que não é marca (no 4 e
 * no 5) ou a marca imediatamente anterior pelas regras da lookup (no 6). Na ligadura a marca vai no último componente
 * (o mOS não guarda de qual componente a marca veio). */
static long gpos_mark(sh_t *s, unsigned type, long so, unsigned flag, long mfs, long i) {
    if (!s->ox || !s->oy || !s->att || R16(so) != 1) return -1;
    long mc = cov_at(s->t, s->n, so + R16(so + 2), s->g[i]);
    if (mc < 0) return -1;
    unsigned ncls = R16(so + 6);
    long markarr = so + R16(so + 8), barr = so + R16(so + 10), j;
    if (type == 6) {
        j = prev_pos(s, flag, mfs, i);
        if (j < 0 || !is_mark(s, s->g[j])) return -1;
    } else {
        for (j = i - 1; j >= 0 && (s->g[j] == CTS_DELETED || is_mark(s, s->g[j])); j--) {}
        if (j < 0) return -1;
    }
    long bc = cov_at(s->t, s->n, so + R16(so + 4), s->g[j]);
    if (bc < 0) return -1;
    unsigned cls = R16(markarr + 2 + 4 * mc);
    if (cls >= ncls) return -1;
    long a;
    if (type == 5) {
        if (bc >= (long)R16(barr)) return -1;
        long la = barr + R16(barr + 2 + 2 * bc);
        unsigned comps = R16(la);
        if (!comps) return -1;
        long rec = la + 2 + (long)(comps - 1) * 2 * ncls + 2 * cls;
        a = R16(rec) ? la + R16(rec) : 0;
    } else {
        if (bc >= (long)R16(barr)) return -1;
        long rec = barr + 2 + (bc * ncls + cls) * 2;
        a = R16(rec) ? barr + R16(rec) : 0;
    }
    int bx, by;
    if (!anchor(s, a, &bx, &by)) return -1;
    return attach(s, i, j, markarr, mc, bx, by);
}
static long apply_sub(sh_t *s, unsigned type, long so, unsigned flag, long mfs, long i, int depth) {
    if (!s->gpos) {
        switch (type) {
        case 1: return gsub_single(s, so, i);
        case 2: return gsub_multiple(s, so, i);
        case 4: return gsub_liga(s, so, flag, mfs, i);
        case 5: return ctx_sub(s, 0, so, flag, mfs, i, depth);
        case 6: return ctx_sub(s, 1, so, flag, mfs, i, depth);
        case 7: if (R16(so) == 1 && R16(so + 2) != 7) return apply_sub(s, R16(so + 2), so + (long)r32(s->t, s->n, so + 4), flag, mfs, i, depth);
                return -1;
        }
    } else {
        switch (type) {
        case 1: return gpos_single(s, so, i);
        case 2: return gpos_pair(s, so, flag, mfs, i);
        case 4: case 5: case 6: return gpos_mark(s, type, so, flag, mfs, i);
        case 7: return ctx_sub(s, 0, so, flag, mfs, i, depth);
        case 8: return ctx_sub(s, 1, so, flag, mfs, i, depth);
        case 9: if (R16(so) == 1 && R16(so + 2) != 9) return apply_sub(s, R16(so + 2), so + (long)r32(s->t, s->n, so + 4), flag, mfs, i, depth);
                return -1;
        }
    }
    return -1;
}

/* marca em mark[] as lookups das features pedidas no LangSys escolhido; devolve quantas */
static long collect(const sh_t *s, unsigned script, const unsigned *feats, int nf, u8 *mark, long nlook) {
    long sl = R16(4), fl = R16(6), rec = -1, got = 0;
    unsigned ns = R16(sl), k;
    unsigned want[3] = {script ? script : CTS_TAG('l', 'a', 't', 'n'), CTS_TAG('D', 'F', 'L', 'T'), CTS_TAG('l', 'a', 't', 'n')};
    if (!sl || !fl || !ns) return 0;
    for (int w = 0; w < 3 && rec < 0; w++)
        for (k = 0; k < ns; k++) if (r32(s->t, s->n, sl + 2 + 6 * (long)k) == want[w]) { rec = sl + 2 + 6 * (long)k; break; }
    if (rec < 0) rec = sl + 2;
    long so = sl + R16(rec + 4), ls = R16(so) ? so + R16(so) : (R16(so + 2) ? so + R16(so + 8) : 0);
    if (!ls) return 0;
    unsigned req = R16(ls + 2), nfi = R16(ls + 4), nfeat = R16(fl);
    for (long q = -1; q < (long)nfi; q++) {
        unsigned fi = q < 0 ? req : R16(ls + 6 + 2 * q);
        if (fi >= nfeat) continue;
        long fr = fl + 2 + 6 * (long)fi;
        unsigned tag = r32(s->t, s->n, fr);
        u8 bit = 0;
        if (q < 0) bit = CTS_ALL;
        for (int f = 0; f < nf && !bit; f++) if (feats[f] == tag) bit = CTS_ALL;
        /* formas posicionais: só valem com a análise de junção (s->mk) e só nos glifos da forma */
        if (!bit && s->mk) {
            if (tag == CTS_TAG('i', 's', 'o', 'l')) bit = 1u << (CTS_FORM_ISOL - 1);
            else if (tag == CTS_TAG('f', 'i', 'n', 'a')) bit = 1u << (CTS_FORM_FINA - 1);
            else if (tag == CTS_TAG('m', 'e', 'd', 'i')) bit = 1u << (CTS_FORM_MEDI - 1);
            else if (tag == CTS_TAG('i', 'n', 'i', 't')) bit = 1u << (CTS_FORM_INIT - 1);
        }
        if (!bit) continue;
        long fo = fl + R16(fr + 4);
        unsigned nl = R16(fo + 2);
        for (unsigned j = 0; j < nl; j++) {
            unsigned li = R16(fo + 4 + 2 * (long)j);
            if ((long)li < nlook) { if (!mark[li]) got++; mark[li] |= bit; }
        }
    }
    return got;
}
static long run_lookups(sh_t *s, unsigned script, const unsigned *feats, int nf) {
    long ll = R16(8), nlook;
    if (!s->t || s->n < 10 || !ll) return 0;
    s->ll = ll;
    nlook = R16(ll);
    if (!nlook) return 0;
    u8 *mark = calloc((size_t)nlook, 1);
    if (!mark) return 0;
    long got = collect(s, script, feats, nf, mark, nlook);
    for (long li = 0; li < nlook && got; li++) {
        if (!mark[li]) continue;
        long lo = lookup_off(s, (unsigned)li);
        if (!lo) continue;
        unsigned type = R16(lo), flag = R16(lo + 2), sc = R16(lo + 4);
        long mfs = (flag & 0x10) ? (long)R16(lo + 6 + 2 * (long)sc) : -1;
        u8 m = mark[li];
        for (long i = 0; i < s->len;) {
            long r = -1;
            if (!skipped(s, flag, mfs, s->g[i]) && ((m & CTS_ALL) || (s->mk && s->mk[i] && (m & (1u << (s->mk[i] - 1))))))
                for (unsigned k = 0; k < sc && r < 0; k++) r = apply_sub(s, type, lo + R16(lo + 6 + 2 * (long)k), flag, mfs, i, 0);
            i = r >= i ? r + 1 : i + 1;
        }
    }
    free(mark);
    return got;
}

long cts_substitute(const cts_font_t *f, unsigned script, const unsigned *feats, int nfeats, unsigned short *g, long n) {
    if (!f || !f->gsub || !g || n <= 0) return 0;
    u16 *orig = malloc((size_t)n * sizeof *orig);
    if (!orig) return 0;
    for (long i = 0; i < n; i++) orig[i] = g[i];
    sh_t s = {f->gsub, f->ngsub, f->gdef, f->ngdef, 0, g, n, 0, 0, n, 0, 0, 0, 0, 0};
    run_lookups(&s, script, feats, nfeats);
    long ch = 0;
    for (long i = 0; i < n; i++) ch += orig[i] != g[i];
    free(orig);
    return ch;
}

/* tabela 'kern' antiga: versão 0, subtabelas horizontais de formato 0 (pares ordenados por (esquerda<<16 | direita)) */
static int kern_old(const cts_font_t *f, const u16 *g, long n, int *dx) {
    const u8 *t = f->kern;
    long tn = f->nkern, o = 4;
    int any = 0;
    if (!t || tn < 4 || r16(t, tn, 0) != 0) return 0;
    unsigned nt = r16(t, tn, 2);
    for (unsigned k = 0; k < nt && o + 6 <= tn; k++) {
        unsigned len = r16(t, tn, o + 2), covf = r16(t, tn, o + 4);
        if ((covf >> 8) == 0 && (covf & 1) && !(covf & 4)) {
            long np = r16(t, tn, o + 6), pa = o + 14;
            for (long i = 0; i < n; i++) {
                long j = i + 1;
                if (g[i] == CTS_DELETED) continue;
                while (j < n && g[j] == CTS_DELETED) j++;
                if (j >= n) break;
                u32 key = (u32)g[i] << 16 | g[j];
                long lo = 0, hi = np - 1;
                while (lo <= hi) {
                    long m = (lo + hi) / 2;
                    u32 v = r32(t, tn, pa + 6 * m);
                    if (v == key) {
                        int val = (int)(short)r16(t, tn, pa + 6 * m + 4);
                        if (covf & 8) dx[i] = val; else dx[i] += val;
                        any = 1;
                        break;
                    }
                    if (v < key) lo = m + 1; else hi = m - 1;
                }
            }
        }
        if (len < 6) break;
        o += len;
    }
    return any;
}

int cts_kern(const cts_font_t *f, unsigned script, const unsigned short *g, long n, int *dx) {
    if (!f || !g || !dx || n <= 0) return 0;
    if (f->gpos) {
        static const unsigned kf[] = {CTS_TAG('k', 'e', 'r', 'n')};
        int *before = malloc((size_t)n * sizeof *before);
        if (before) {
            for (long i = 0; i < n; i++) before[i] = dx[i];
            sh_t s = {f->gpos, f->ngpos, f->gdef, f->ngdef, 0, (u16 *)g, n, dx, 1, n, 0, 0, 0, 0, 0};
            long got = run_lookups(&s, script, kf, 1);
            int any = 0;
            for (long i = 0; i < n; i++) any |= before[i] != dx[i];
            free(before);
            if (got) return any;
        }
    }
    return kern_old(f, g, n, dx);
}

int cts_line(const cts_font_t *f, unsigned script, int liga, unsigned short *g, long n, const unsigned char *kern_off, int *dx) {
    static const unsigned feats[] = {CTS_TAG('c', 'c', 'm', 'p'), CTS_TAG('l', 'o', 'c', 'l'), CTS_TAG('r', 'l', 'i', 'g'),
                                     CTS_TAG('c', 'a', 'l', 't'), CTS_TAG('r', 'c', 'l', 't'), CTS_TAG('l', 'i', 'g', 'a'),
                                     CTS_TAG('c', 'l', 'i', 'g'), CTS_TAG('d', 'l', 'i', 'g')};
    int nf = liga <= 0 ? 5 : liga == 1 ? 7 : 8, ch = 0;
    if (!f || !g || !dx || n <= 0) return 0;
    if (f->gsub && cts_substitute(f, script, feats, nf, g, n)) ch = 1;
    if ((f->gpos || f->kern) && cts_kern(f, script, g, n, dx)) {
        for (long i = 0; i < n; i++) {
            if (!dx[i]) continue;
            if (g[i] == CTS_DELETED) { dx[i] = 0; continue; }
            long j = i + 1;
            while (j < n && g[j] == CTS_DELETED) j++;
            if (kern_off && (kern_off[i] || (j < n && kern_off[j]))) { dx[i] = 0; continue; }
            ch = 1;
        }
    }
    return ch;
}

/* ---------------------------------------------------------------- junção do árabe (Unicode, capítulo 9.2)
 * Joining_Type por faixa: U não junta, R junta com o anterior, D com os dois lados, C causa junção (tatweel, ZWJ),
 * T transparente (marcas e formatação). Fora das faixas: as marcas combinantes comuns são T, o resto é U. Tabela
 * escrita a partir do ArabicShaping.txt e conferida no host contra o CoreText do macOS em todos os caracteres que a
 * Noto Sans Arabic cobre (tools/ct_shape_host.c). */
enum { JT_U, JT_R, JT_D, JT_C, JT_T, JT_L };
static const struct { unsigned short a, b; unsigned char t; } jt_tab[] = {
    {0x0600, 0x0605, JT_U}, {0x0610, 0x061A, JT_T}, {0x061C, 0x061C, JT_T}, {0x0620, 0x0620, JT_D}, {0x0621, 0x0621, JT_U},
    {0x0622, 0x0625, JT_R}, {0x0626, 0x0626, JT_D}, {0x0627, 0x0627, JT_R}, {0x0628, 0x0628, JT_D}, {0x0629, 0x0629, JT_R},
    {0x062A, 0x062E, JT_D}, {0x062F, 0x0632, JT_R}, {0x0633, 0x063F, JT_D}, {0x0640, 0x0640, JT_C}, {0x0641, 0x0647, JT_D},
    {0x0648, 0x0648, JT_R}, {0x0649, 0x064A, JT_D}, {0x064B, 0x065F, JT_T}, {0x066E, 0x066F, JT_D}, {0x0670, 0x0670, JT_T},
    {0x0671, 0x0673, JT_R}, {0x0674, 0x0674, JT_U}, {0x0675, 0x0677, JT_R}, {0x0678, 0x0687, JT_D}, {0x0688, 0x0699, JT_R},
    {0x069A, 0x06BF, JT_D}, {0x06C0, 0x06C0, JT_R}, {0x06C1, 0x06C2, JT_D}, {0x06C3, 0x06CB, JT_R}, {0x06CC, 0x06CC, JT_D},
    {0x06CD, 0x06CD, JT_R}, {0x06CE, 0x06CE, JT_D}, {0x06CF, 0x06CF, JT_R}, {0x06D0, 0x06D1, JT_D}, {0x06D2, 0x06D3, JT_R},
    {0x06D5, 0x06D5, JT_R}, {0x06D6, 0x06DC, JT_T}, {0x06DD, 0x06DD, JT_U}, {0x06DF, 0x06E4, JT_T}, {0x06E7, 0x06E8, JT_T},
    {0x06EA, 0x06ED, JT_T}, {0x06EE, 0x06EF, JT_R}, {0x06FA, 0x06FC, JT_D}, {0x06FF, 0x06FF, JT_D},
    {0x0710, 0x0710, JT_R}, {0x0711, 0x0711, JT_T}, {0x0712, 0x0714, JT_D}, {0x0715, 0x0719, JT_R}, {0x071A, 0x071D, JT_D},
    {0x071E, 0x071E, JT_R}, {0x071F, 0x0727, JT_D}, {0x0728, 0x0728, JT_R}, {0x0729, 0x0729, JT_D}, {0x072A, 0x072A, JT_R},
    {0x072B, 0x072B, JT_D}, {0x072C, 0x072C, JT_R}, {0x072D, 0x072E, JT_D}, {0x072F, 0x072F, JT_R}, {0x0730, 0x074A, JT_T},
    {0x074D, 0x074D, JT_R}, {0x074E, 0x0758, JT_D}, {0x0759, 0x075B, JT_R}, {0x075C, 0x076A, JT_D}, {0x076B, 0x076C, JT_R},
    {0x076D, 0x0770, JT_D}, {0x0771, 0x0771, JT_R}, {0x0772, 0x0772, JT_D}, {0x0773, 0x0774, JT_R}, {0x0775, 0x0777, JT_D},
    {0x0778, 0x0779, JT_R}, {0x077A, 0x077F, JT_D}, {0x07CA, 0x07EA, JT_D}, {0x07EB, 0x07F3, JT_T}, {0x07FA, 0x07FA, JT_C},
    {0x07FD, 0x07FD, JT_T}, {0x0860, 0x0860, JT_D}, {0x0861, 0x0861, JT_U}, {0x0862, 0x0865, JT_D}, {0x0866, 0x0866, JT_U},
    {0x0867, 0x0867, JT_R}, {0x0868, 0x0868, JT_D}, {0x0869, 0x086A, JT_R}, {0x0870, 0x0882, JT_R}, {0x0883, 0x0885, JT_C},
    {0x0886, 0x0886, JT_D}, {0x0889, 0x088D, JT_D}, {0x088E, 0x088E, JT_R}, {0x0890, 0x0891, JT_U}, {0x0897, 0x089F, JT_T},
    {0x08A0, 0x08A9, JT_D}, {0x08AA, 0x08AC, JT_R}, {0x08AD, 0x08AD, JT_U}, {0x08AE, 0x08AE, JT_R}, {0x08AF, 0x08B0, JT_D},
    {0x08B1, 0x08B2, JT_R}, {0x08B3, 0x08B8, JT_D}, {0x08B9, 0x08B9, JT_R}, {0x08BA, 0x08C8, JT_D}, {0x08CA, 0x08E1, JT_T},
    {0x08E2, 0x08E2, JT_U}, {0x08E3, 0x08FF, JT_T}, {0x1885, 0x1886, JT_T}, {0x200B, 0x200B, JT_T}, {0x200C, 0x200C, JT_U},
    {0x200D, 0x200D, JT_C}, {0x200E, 0x200F, JT_T}, {0x202A, 0x202E, JT_T}, {0x2060, 0x2064, JT_T}, {0xFE00, 0xFE0F, JT_T},
    {0xFE20, 0xFE2F, JT_T}, {0xFEFF, 0xFEFF, JT_T},
};
static int jtype(unsigned c) {
    if ((c >= 0x0300 && c < 0x0370) || (c >= 0x1AB0 && c < 0x1B00) || (c >= 0x1DC0 && c < 0x1E00) || (c >= 0x20D0 && c < 0x2100))
        return JT_T;
    if (c >= 0x10000 || c < 0x0600) return JT_U;
    long lo = 0, hi = (long)(sizeof jt_tab / sizeof jt_tab[0]) - 1;
    while (lo <= hi) {
        long m = (lo + hi) / 2;
        if (c < jt_tab[m].a) hi = m - 1;
        else if (c > jt_tab[m].b) lo = m + 1;
        else return jt_tab[m].t;
    }
    return JT_U;
}
void cts_join(const unsigned *cp, long n, unsigned char *form) {
    long prev = -1;                          /* último caractere não transparente que pode juntar com o seguinte */
    for (long i = 0; i < n; i++) {
        int t = jtype(cp[i]);
        form[i] = CTS_FORM_NONE;
        if (t == JT_T) continue;
        int joins_prev = (t == JT_R || t == JT_D || t == JT_C) && prev >= 0;
        if (joins_prev) {
            /* o anterior passa a juntar com o seguinte: isol vira init, fina vira medi */
            if (form[prev] == CTS_FORM_ISOL) form[prev] = CTS_FORM_INIT;
            else if (form[prev] == CTS_FORM_FINA) form[prev] = CTS_FORM_MEDI;
        }
        if (t == JT_R || t == JT_D || t == JT_C || t == JT_L) form[i] = joins_prev ? CTS_FORM_FINA : CTS_FORM_ISOL;
        prev = (t == JT_D || t == JT_C || t == JT_L) ? i : -1;
    }
}

/* ---------------------------------------------------------------- shaping completo (cts_shape) */
static int hadv(const unsigned char *hmtx, long nhmtx, unsigned nhm, unsigned g) {
    if (!hmtx || !nhm) return 0;
    long o = 4L * (g < nhm ? g : nhm - 1);
    return o + 2 <= nhmtx ? (int)(hmtx[o] << 8 | hmtx[o + 1]) : 0;
}
long cts_shape(const cts_font_t *f, unsigned script, int liga, int join, int rtl, const unsigned *cp,
               const unsigned char *kern_off, const unsigned char *hmtx, long nhmtx, unsigned nhm, cts_buf_t *b) {
    static const unsigned gsubf[] = {CTS_TAG('c', 'c', 'm', 'p'), CTS_TAG('l', 'o', 'c', 'l'), CTS_TAG('r', 'l', 'i', 'g'),
                                     CTS_TAG('c', 'a', 'l', 't'), CTS_TAG('r', 'c', 'l', 't'), CTS_TAG('m', 's', 'e', 't'),
                                     CTS_TAG('l', 'i', 'g', 'a'), CTS_TAG('c', 'l', 'i', 'g'), CTS_TAG('d', 'l', 'i', 'g')};
    static const unsigned gposf[] = {CTS_TAG('k', 'e', 'r', 'n'), CTS_TAG('m', 'a', 'r', 'k'), CTS_TAG('m', 'k', 'm', 'k'),
                                     CTS_TAG('d', 'i', 's', 't'), CTS_TAG('a', 'b', 'v', 'm'), CTS_TAG('b', 'l', 'w', 'm')};
    if (!b || !b->g || !b->cl || !b->adv || !b->ox || !b->oy || b->n <= 0 || b->cap < b->n) return b ? b->n : 0;
    long n0 = b->n, cap = b->cap;
    u8 *mk = calloc((size_t)cap, 1);
    long *att = malloc((size_t)cap * sizeof *att);
    if (!mk || !att) { free(mk); free(att); return -1; }
    if (join && cp) {
        u8 *fm = malloc((size_t)n0);
        if (!fm) { free(mk); free(att); return -1; }
        cts_join(cp, n0, fm);
        for (long i = 0; i < n0; i++) mk[i] = fm[b->cl[i] >= 0 && b->cl[i] < n0 ? b->cl[i] : i];
        free(fm);
    }
    /* GSUB */
    if (f && f->gsub) {
        /* mk anda junto com os glifos mesmo sem junção (fica zerado: as formas posicionais não se aplicam) */
        sh_t s = {f->gsub, f->ngsub, f->gdef, f->ngdef, 0, b->g, b->n, 0, 0, cap, b->cl, mk, 0, 0, 0};
        int nf = liga <= 0 ? 6 : liga == 1 ? 8 : 9;
        run_lookups(&s, script, gsubf, nf);
        b->n = s.len;
    }
    /* avanços do hmtx; as marcas (classe 3 do GDEF) ficam com avanço zero */
    sh_t q = {f ? f->gpos : 0, f ? f->ngpos : 0, f ? f->gdef : 0, f ? f->ngdef : 0, 0, b->g, b->n, b->adv, 1, cap, b->cl, 0, b->ox, b->oy, att};
    for (long i = 0; i < b->n; i++) {
        b->ox[i] = b->oy[i] = 0;
        att[i] = -1;
        b->adv[i] = b->g[i] == CTS_DELETED ? 0 : hadv(hmtx, nhmtx, nhm, b->g[i]);
        if (b->g[i] != CTS_DELETED && is_mark(&q, b->g[i])) b->adv[i] = 0;
    }
    /* GPOS (o kerning entra por cima dos avanços; kern_off desliga o kerning dos pares marcados) */
    if (f && f->gpos) {
        int *before = malloc((size_t)b->n * sizeof *before);
        if (before) for (long i = 0; i < b->n; i++) before[i] = b->adv[i];
        run_lookups(&q, script, gposf, 6);
        if (before && kern_off)
            for (long i = 0; i < b->n; i++) {
                if (b->adv[i] == before[i]) continue;
                long c = b->cl[i];
                long j = i + 1;
                while (j < b->n && (b->g[j] == CTS_DELETED || b->cl[j] == c)) j++;
                if ((c >= 0 && c < n0 && kern_off[c]) || (j < b->n && b->cl[j] >= 0 && b->cl[j] < n0 && kern_off[b->cl[j]]))
                    b->adv[i] = before[i];
            }
        free(before);
    } else if (f && f->kern) {
        int *dx = calloc((size_t)b->n, sizeof *dx);
        if (dx && kern_old(f, b->g, b->n, dx))
            for (long i = 0; i < b->n; i++) {
                long j = i + 1;
                while (j < b->n && b->g[j] == CTS_DELETED) j++;
                if (kern_off && ((b->cl[i] >= 0 && b->cl[i] < n0 && kern_off[b->cl[i]]) ||
                                 (j < b->n && b->cl[j] >= 0 && b->cl[j] < n0 && kern_off[b->cl[j]]))) continue;
                b->adv[i] += dx[i];
            }
        free(dx);
    }
    /* marcas: a posição da base mais os avanços entre a base e a marca (HarfBuzz, propagate_attachment_offsets) */
    for (long i = 0; i < b->n; i++) {
        long j = att[i];
        if (j < 0 || j >= i) continue;
        b->ox[i] += b->ox[j];
        b->oy[i] += b->oy[j];
        if (!rtl) for (long k = j; k < i; k++) b->ox[i] -= b->adv[k];
        else for (long k = j + 1; k <= i; k++) b->ox[i] += b->adv[k];
    }
    /* invisíveis (Default_Ignorable_Code_Point mais usados): o glifo do espaço sem avanço */
    if (cp)
        for (long i = 0; i < b->n; i++) {
            if (b->g[i] == CTS_DELETED || b->cl[i] < 0 || b->cl[i] >= n0) continue;
            unsigned c = cp[b->cl[i]];
            if (c == 0xAD || c == 0x34F || c == 0x61C || (c >= 0x180B && c <= 0x180F) || (c >= 0x200B && c <= 0x200F) ||
                (c >= 0x202A && c <= 0x202E) || (c >= 0x2060 && c <= 0x206F) || (c >= 0xFE00 && c <= 0xFE0F) || c == 0xFEFF) {
                if (b->space) b->g[i] = b->space;
                b->adv[i] = 0;
            }
        }
    /* tira os componentes absorvidos pelas ligaduras */
    long k = 0;
    for (long i = 0; i < b->n; i++) {
        if (b->g[i] == CTS_DELETED) continue;
        if (k != i) { b->g[k] = b->g[i]; b->cl[k] = b->cl[i]; b->adv[k] = b->adv[i]; b->ox[k] = b->ox[i]; b->oy[k] = b->oy[i]; }
        k++;
    }
    b->n = k;
    free(mk);
    free(att);
    return k;
}
