/* mOS — física e geometria da rolagem (ver appkit_scroll_core.h). Teste de host: -DCX_SK_HOST. */
#ifdef CX_SK_HOST
#include <math.h>
#else
double exp(double);
double log(double);
#endif
#include "appkit_scroll_core.h"

static double absd(double v) { return v < 0 ? -v : v; }
static double clampd(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }

/* ================================================================ momento */
/* 0,998 por milissegundo (a "desaceleração normal" do macOS): k = -ln(0,998) × 1000 ≈ 2,002/s */
#define SK_DECEL 2.002002669
/* a inércia para quando a velocidade cai abaixo de ~1 pt/s ou quando falta menos que a tolerância */
#define SK_VMIN 1.0

static double stop_time(double v, double k, double tol) {
    double a = absd(v);
    double vmin = SK_VMIN;
    /* parar quando o que resta andar (v/k) fica abaixo da tolerância, se ela for maior */
    if (tol > 0 && tol * k > vmin) vmin = tol * k;
    if (a <= vmin) return 0;
    return log(a / vmin) / k;
}

void sk_momentum_init(sk_momentum *m, sk_pt origin, sk_pt velocity, sk_rect doc, sk_pt clip_origin, double clip_w,
                      double clip_h, double tol_w, double tol_h) {
    m->origin = origin;
    m->velocity = velocity;
    m->k = SK_DECEL;
    m->tolx = tol_w > 0 ? tol_w : 0.5;
    m->toly = tol_h > 0 ? tol_h : 0.5;
    m->minx = doc.x;
    m->miny = doc.y;
    m->maxx = doc.x + doc.w - clip_w;
    m->maxy = doc.y + doc.h - clip_h;
    if (m->maxx < m->minx) m->maxx = m->minx;
    if (m->maxy < m->miny) m->maxy = m->miny;
    (void)clip_origin;
    double tx = stop_time(velocity.x, m->k, m->tolx), ty = stop_time(velocity.y, m->k, m->toly);
    m->duration = tx > ty ? tx : ty;
    /* destino livre: x0 + v/k × (1 − e^(−kT)); depois, preso aos limites do documento */
    double f = m->duration > 0 ? (1 - exp(-m->k * m->duration)) / m->k : 0;
    m->dest.x = clampd(origin.x + velocity.x * f, m->minx, m->maxx);
    m->dest.y = clampd(origin.y + velocity.y * f, m->miny, m->maxy);
    /* bateu na borda: a mesma duração, com a curva escalada até a borda (para nela, sem ultrapassar) */
}

void sk_momentum_set_destination(sk_momentum *m, sk_pt dest) {
    m->dest.x = clampd(dest.x, m->minx, m->maxx);
    m->dest.y = clampd(dest.y, m->miny, m->maxy);
    if (m->duration <= 0 && (m->dest.x != m->origin.x || m->dest.y != m->origin.y)) m->duration = 0.35;
}

/* a curva é a da desaceleração exponencial normalizada: s(t) = (1 − e^(−kt)) / (1 − e^(−kT)), de 0 a 1 em [0, T] */
static double frac(const sk_momentum *m, double t) {
    if (m->duration <= 0 || t >= m->duration) return 1;
    if (t <= 0) return 0;
    double den = 1 - exp(-m->k * m->duration);
    return den > 0 ? (1 - exp(-m->k * t)) / den : 1;
}
sk_pt sk_momentum_position(const sk_momentum *m, double t) {
    double s = frac(m, t);
    sk_pt p = {m->origin.x + (m->dest.x - m->origin.x) * s, m->origin.y + (m->dest.y - m->origin.y) * s};
    return p;
}
sk_pt sk_momentum_velocity(const sk_momentum *m, double t) {
    sk_pt v = {0, 0};
    if (m->duration <= 0 || t >= m->duration || t < 0) return v;
    double den = 1 - exp(-m->k * m->duration);
    if (den <= 0) return v;
    double ds = m->k * exp(-m->k * t) / den;
    v.x = (m->dest.x - m->origin.x) * ds;
    v.y = (m->dest.y - m->origin.y) * ds;
    return v;
}

/* ================================================================ eixo predominante */
/* janela de 0,15 s; trava quando um eixo tem mais que o dobro do outro e já andou 4 pt; destrava quando o gesto
 * para por mais de 0,3 s (reset implícito) */
#define SK_AX_WIN 0.15
#define SK_AX_RATIO 2.0
#define SK_AX_MIN 4.0

void sk_axis_reset(sk_axis_filter *f) {
    f->n = f->head = 0;
    f->locked = 0;
}

sk_pt sk_axis_filter_delta(sk_axis_filter *f, sk_pt d, double ts) {
    if (f->n > 0) {
        int last = (f->head + 7) & 7;
        if (ts - f->t[last] > 0.3 || ts < f->t[last]) sk_axis_reset(f);
    }
    f->t[f->head] = ts;
    f->dx[f->head] = d.x;
    f->dy[f->head] = d.y;
    f->head = (f->head + 1) & 7;
    if (f->n < 8) f->n++;
    double sx = 0, sy = 0;
    for (int i = 0; i < f->n; i++) {
        int k = (f->head + 7 - i) & 7;
        if (ts - f->t[k] > SK_AX_WIN) break;
        sx += absd(f->dx[k]);
        sy += absd(f->dy[k]);
    }
    if (!f->locked) {
        if (sx >= SK_AX_MIN && sx > sy * SK_AX_RATIO) f->locked = 1;
        else if (sy >= SK_AX_MIN && sy > sx * SK_AX_RATIO) f->locked = 2;
    }
    sk_pt o = d;
    if (f->locked == 1) o.y = 0;
    else if (f->locked == 2) o.x = 0;
    return o;
}

/* ================================================================ borracha */
/* e(r) = D × (1 − 1/(1 + c·r/D)): perto de c·r para puxão curto, nunca passa de D. c = 0,55, D = 400 pt */
#define SK_RB_C 0.55
#define SK_RB_D 400.0
double sk_elastic_for_rebound(double r) {
    double a = absd(r);
    double e = SK_RB_D * (1 - 1 / (1 + SK_RB_C * a / SK_RB_D));
    return r < 0 ? -e : e;
}
double sk_rebound_for_elastic(double e) {
    double a = absd(e);
    if (a >= SK_RB_D * 0.999) a = SK_RB_D * 0.999;
    double r = (SK_RB_D / SK_RB_C) * (1 / (1 - a / SK_RB_D) - 1);
    return e < 0 ? -r : r;
}
/* x(t) = (x0 + (v0 + w·x0)·t)·e^(−w·t), w = 10/s (rigidez 100): volta a zero sem passar dele */
double sk_elastic_for_time(double x0, double v0, double t) {
    const double w = 10.0;
    if (t <= 0) return x0;
    return (x0 + (v0 + w * x0) * t) * exp(-w * t);
}

/* ================================================================ barra de rolagem */
sk_rect sk_scroller_track(const sk_scroller *s) {
    double in = s->inset > 0 ? s->inset : 0;
    sk_rect r = {in, in, s->w - 2 * in, s->h - 2 * in};
    if (r.w < 0) r.w = 0;
    if (r.h < 0) r.h = 0;
    return r;
}
sk_rect sk_scroller_knob(const sk_scroller *s) {
    sk_rect t = sk_scroller_track(s);
    double len = s->horizontal ? t.w : t.h;
    double prop = clampd(s->proportion, 0, 1);
    double kl = len * prop, mn = s->min_knob > 0 ? s->min_knob : 18;
    if (kl < mn) kl = mn;
    if (kl > len) kl = len;
    double pos = (len - kl) * clampd(s->value, 0, 1);
    sk_rect k = t;
    if (s->horizontal) { k.x = t.x + pos; k.w = kl; }
    else { k.y = t.y + pos; k.h = kl; }
    return k;
}
double sk_scroller_value_at(const sk_scroller *s, sk_pt p) {
    sk_rect t = sk_scroller_track(s), k = sk_scroller_knob(s);
    double len = s->horizontal ? t.w : t.h, kl = s->horizontal ? k.w : k.h;
    if (len - kl <= 0) return 0;
    double c = (s->horizontal ? p.x - t.x : p.y - t.y) - kl / 2;
    return clampd(c / (len - kl), 0, 1);
}
