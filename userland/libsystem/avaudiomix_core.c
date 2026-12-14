/*
 * mOS libSystem — núcleo do AVAudioMixInputParameters. Código original do mOS (MIT).
 *
 * Comportamento medido no AVFoundation do macOS 27.2 (14 dez. 2026, sondas em tools/avaudiomix_test.m):
 *  - setVolume:atTime: guarda uma "rampa aberta" {t, +infinito, v, v}; setVolumeRampFromStartVolume:... guarda
 *    {início, duração, v0, v1}. O tempo (e a duração) tem de ser numérico; senão o macOS lança exceção.
 *  - Uma entrada com o mesmo início substitui a anterior, aberta ou não. Fora isso, é conflito (exceção) quando:
 *    a nova aberta cai dentro de uma rampa finita; uma aberta existente cai dentro da nova rampa finita; duas rampas
 *    finitas se cruzam (duração <= 0 não cruza nada). Uma aberta antes de outra entrada não conflita: ela termina onde a
 *    seguinte começa.
 *  - getVolumeRampForTime: toma a última entrada com início <= t. Se t está antes do fim dela, devolve essa (a aberta
 *    com a duração até a entrada seguinte, ou +infinito se é a última); senão devolve a seguinte como está guardada
 *    (a aberta com +infinito); sem seguinte, NÃO. Antes da primeira entrada, devolve a primeira como está guardada.
 *  - A curva que a leitura aplica (AVAssetReaderAudioMixOutput): 1,0 antes da primeira entrada; dentro de uma rampa
 *    finita, a interpolação linear; depois dela, o volume final até a entrada seguinte; uma aberta vai em linha reta até
 *    o volume inicial da entrada seguinte (sem seguinte, fica no volume dela). O ganho aplicado anda atrás da curva no máximo 40 por
 *    segundo (um salto de 1,0 leva 25 ms, uma rampa de 1,0 em 2 ms também). O macOS faz isso por blocos e um ou dois quadros mais tarde:
 *    a diferença medida contra ele fica abaixo de 0,02 de ganho (tools/avaudiomix_test.m). Diverge mais quando o salto é
 *    seguido de uma rampa íngreme ou no sentido contrário: 0 -> 1 em 5 ms partindo de 1,0 (o macOS desce só até 0,999, o
 *    mOS até 0,83); 1,0 -> 0,5 subindo a 10/s e 0,2 -> 0,9 descendo a 20/s (o macOS muda de uma execução para outra: 0,02 a
 *    0,13 de diferença).
 */
#include "avaudiomix_core.h"

void *realloc(void *p, unsigned long n);
void free(void *p);
amx_time_t CMTimeAdd(amx_time_t a, amx_time_t b);
amx_time_t CMTimeSubtract(amx_time_t a, amx_time_t b);
int32_t CMTimeCompare(amx_time_t a, amx_time_t b);
double CMTimeGetSeconds(amx_time_t t);

#define F_VALID 1u
#define F_IMPLIED 28u   /* +inf, -inf, indefinido */
static const amx_time_t T_POSINF = {0, 0, 5u, 0};
static int numeric(amx_time_t t) { return (t.flags & (F_VALID | F_IMPLIED)) == F_VALID; }
static int cmp(amx_time_t a, amx_time_t b) { return CMTimeCompare(a, b); }

/* rampa finita com duração positiva contém t? */
static int finite_has(const amx_ramp_t *r, amx_time_t t) {
    if (r->open || r->d.value <= 0) return 0;
    if (cmp(t, r->s) < 0) return 0;
    return cmp(t, CMTimeAdd(r->s, r->d)) < 0;
}
static int conflicts(const amx_ramp_t *e, const amx_ramp_t *n) {
    if (n->open && e->open) return 0;
    if (n->open) return finite_has(e, n->s);
    if (e->open) return finite_has(n, e->s);
    if (n->d.value <= 0 || e->d.value <= 0) return 0;
    amx_time_t ne = CMTimeAdd(n->s, n->d), ee = CMTimeAdd(e->s, e->d);
    amx_time_t s = cmp(n->s, e->s) >= 0 ? n->s : e->s;
    amx_time_t f = cmp(ne, ee) <= 0 ? ne : ee;
    return cmp(s, f) < 0;
}
static int insert(amx_list_t *l, const amx_ramp_t *n) {
    int same = -1;
    for (int i = 0; i < l->n; i++) {
        if (cmp(l->r[i].s, n->s) == 0) { same = i; continue; }
        if (conflicts(&l->r[i], n)) return AMX_OVERLAP;
    }
    if (same >= 0) { l->r[same] = *n; return AMX_OK; }
    if (l->n == l->cap) {
        int nc = l->cap ? l->cap * 2 : 4;
        amx_ramp_t *nr = realloc(l->r, (unsigned long)nc * sizeof *nr);
        if (!nr) return AMX_NOMEM;
        l->r = nr;
        l->cap = nc;
    }
    int at = l->n;
    while (at > 0 && cmp(l->r[at - 1].s, n->s) > 0) { l->r[at] = l->r[at - 1]; at--; }
    l->r[at] = *n;
    l->n++;
    return AMX_OK;
}
int amx_set_volume(amx_list_t *l, float v, amx_time_t t) {
    if (!numeric(t)) return AMX_NOT_NUMERIC;
    amx_ramp_t n = {t, T_POSINF, v, v, 1};
    return insert(l, &n);
}
int amx_set_ramp(amx_list_t *l, float v0, float v1, amx_time_t start, amx_time_t dur) {
    if (!numeric(start) || !numeric(dur)) return AMX_NOT_NUMERIC;
    amx_ramp_t n = {start, dur, v0, v1, 0};
    return insert(l, &n);
}
int amx_get(const amx_list_t *l, amx_time_t t, float *v0, float *v1, amx_time_t *rs, amx_time_t *rd) {
    if (!l || !numeric(t) || !l->n) return 0;
    int k = -1;
    while (k + 1 < l->n && cmp(l->r[k + 1].s, t) <= 0) k++;
    int i = k < 0 ? 0 : k;
    amx_time_t d = l->r[i].d;
    if (k >= 0) {
        const amx_ramp_t *r = &l->r[k];
        int in;
        if (r->open) {
            in = k + 1 >= l->n || cmp(t, l->r[k + 1].s) < 0;
            if (in && k + 1 < l->n) d = CMTimeSubtract(l->r[k + 1].s, r->s);
        } else in = cmp(t, CMTimeAdd(r->s, r->d)) < 0;
        if (!in) {
            if (k + 1 >= l->n) return 0;
            i = k + 1;   /* entre duas entradas: a seguinte, como está guardada */
            d = l->r[i].d;
        }
    }
    {
        const amx_ramp_t *r = &l->r[i];
        if (v0) *v0 = r->v0;
        if (v1) *v1 = r->v1;
        if (rs) *rs = r->s;
        if (rd) *rd = d;
        return 1;
    }
    return 0;
}
int amx_copy(amx_list_t *dst, const amx_list_t *src) {
    dst->r = 0;
    dst->n = dst->cap = 0;
    if (!src || !src->n) return AMX_OK;
    dst->r = realloc(0, (unsigned long)src->n * sizeof *dst->r);
    if (!dst->r) return AMX_NOMEM;
    for (int i = 0; i < src->n; i++) dst->r[i] = src->r[i];
    dst->n = dst->cap = src->n;
    return AMX_OK;
}
int amx_equal(const amx_list_t *a, const amx_list_t *b) {
    int na = a ? a->n : 0, nb = b ? b->n : 0;
    if (na != nb) return 0;
    for (int i = 0; i < na; i++) {
        const amx_ramp_t *x = &a->r[i], *y = &b->r[i];
        if (x->open != y->open || x->v0 != y->v0 || x->v1 != y->v1 || cmp(x->s, y->s) != 0) return 0;
        if (!x->open && cmp(x->d, y->d) != 0) return 0;
    }
    return 1;
}
void amx_free(amx_list_t *l) {
    if (!l) return;
    free(l->r);
    l->r = 0;
    l->n = l->cap = 0;
}

/* índice da última entrada com início <= t (-1 antes da primeira) */
static int seg_of(const amx_list_t *l, double t) {
    int k = -1;
    for (int i = 0; i < l->n && CMTimeGetSeconds(l->r[i].s) <= t; i++) k = i;
    return k;
}
static double vol_seg(const amx_list_t *l, int k, double t) {
    if (k < 0) return 1.0;
    const amx_ramp_t *r = &l->r[k];
    double s = CMTimeGetSeconds(r->s);
    if (r->open) {
        if (k + 1 >= l->n) return r->v0;
        double ns = CMTimeGetSeconds(l->r[k + 1].s);
        return ns > s ? r->v0 + (l->r[k + 1].v0 - r->v0) * (t - s) / (ns - s) : r->v0;
    }
    double d = CMTimeGetSeconds(r->d);
    if (d > 0 && t < s + d) return r->v0 + (r->v1 - r->v0) * (t - s) / d;
    return r->v1;
}
double amx_volume_at(const amx_list_t *l, double t) {
    if (!l || !l->n) return 1.0;
    return vol_seg(l, seg_of(l, t), t);
}
void amx_gains(const amx_list_t *l, amx_render_t *st, double t0, double rate, unsigned n, float *out) {
    double step = rate > 0 ? 40.0 / rate : 1;
    for (unsigned i = 0; i < n; i++) {
        double t = t0 + (rate > 0 ? i / rate : 0);
        double tgt = amx_volume_at(l, t);
        if (!st->started) { st->started = 1; st->y = tgt; }
        double d = tgt - st->y;   /* o ganho anda no máximo 40 por segundo atrás da curva */
        if (d > step) d = step;
        if (d < -step) d = -step;
        st->y += d;
        out[i] = (float)st->y;
    }
}
