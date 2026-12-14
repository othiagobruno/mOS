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

/* GPOS: XAdvance de um ValueRecord (bit 0x4 do ValueFormat) */
static int popc(unsigned v) { int c = 0; for (; v; v &= v - 1) c++; return c; }
static int vr_xadv(const sh_t *s, long rec, unsigned vf) { return (vf & 4) ? (int)(short)R16(rec + 2 * popc(vf & 3)) : 0; }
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
                s->dx[i] += vr_xadv(s, rec + 2, vf1);
                s->dx[j] += vr_xadv(s, rec + 2 + s1, vf2);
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
        s->dx[i] += vr_xadv(s, rec, vf1);
        s->dx[j] += vr_xadv(s, rec + s1, vf2);
        return vf2 ? j : i;
    }
    return -1;
}

static long apply_sub(sh_t *s, unsigned type, long so, unsigned flag, long mfs, long i, int depth) {
    if (!s->gpos) {
        switch (type) {
        case 1: return gsub_single(s, so, i);
        case 4: return gsub_liga(s, so, flag, mfs, i);
        case 5: return ctx_sub(s, 0, so, flag, mfs, i, depth);
        case 6: return ctx_sub(s, 1, so, flag, mfs, i, depth);
        case 7: if (R16(so) == 1 && R16(so + 2) != 7) return apply_sub(s, R16(so + 2), so + (long)r32(s->t, s->n, so + 4), flag, mfs, i, depth);
                return -1;
        }
    } else {
        switch (type) {
        case 2: return gpos_pair(s, so, flag, mfs, i);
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
        int on = q < 0;
        for (int f = 0; f < nf && !on; f++) on = feats[f] == tag;
        if (!on) continue;
        long fo = fl + R16(fr + 4);
        unsigned nl = R16(fo + 2);
        for (unsigned j = 0; j < nl; j++) {
            unsigned li = R16(fo + 4 + 2 * (long)j);
            if ((long)li < nlook && !mark[li]) { mark[li] = 1; got++; }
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
        for (long i = 0; i < s->len;) {
            long r = -1;
            if (!skipped(s, flag, mfs, s->g[i]))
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
    sh_t s = {f->gsub, f->ngsub, f->gdef, f->ngdef, 0, g, n, 0, 0};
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
            sh_t s = {f->gpos, f->ngpos, f->gdef, f->ngdef, 0, (u16 *)g, n, dx, 1};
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
