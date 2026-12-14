/* CMTime, CMTimeRange, relógio e fila de buffers. Sem Objective-C.
 * O arredondamento padrão é metade para longe de zero, como o CMTime da Apple.
 * Infinito, indefinido e inválido não viram um número. Overflow devolve inválido. */
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#define I64_MAX 9223372036854775807LL
#define I64_MIN (-I64_MAX - 1)
static int is_nan(double x) { return x != x; }
static int is_inf(double x) { return x != 0 && x == 2 * x; }
static double dnan(void) { return 0.0 / 0.0; }
static double dpos(void) { return 1.0 / 0.0; }
typedef long long i64;
typedef int i32;
typedef unsigned u32;
typedef struct { i64 value; i32 timescale; u32 flags; i64 epoch; } cm_time_t;
typedef struct { cm_time_t start, duration; } cm_range_t;
typedef struct { cm_time_t duration, presentationTimeStamp, decodeTimeStamp; } cm_timing_t;

enum {
    CMT_VALID = 1u,
    CMT_ROUNDED = 2u,
    CMT_POS_INF = 4u,
    CMT_NEG_INF = 8u,
    CMT_INDEF = 16u
};
static const cm_time_t T_BAD = {0, 0, 0, 0};
const cm_time_t kCMTimePositiveInfinity = {0, 0, CMT_VALID | CMT_POS_INF, 0};
const cm_time_t kCMTimeNegativeInfinity = {0, 0, CMT_VALID | CMT_NEG_INF, 0};
const cm_range_t kCMTimeRangeInvalid = {{0, 0, 0, 0}, {0, 0, 0, 0}};
const cm_timing_t kCMTimingInfoInvalid = {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}};

static int is_valid(cm_time_t t) { return (t.flags & CMT_VALID) != 0; }
static int is_num(cm_time_t t) { return is_valid(t) && !(t.flags & (CMT_POS_INF | CMT_NEG_INF | CMT_INDEF)) && t.timescale > 0; }
static int is_pos(cm_time_t t) { return is_valid(t) && (t.flags & CMT_POS_INF); }
static int is_neg(cm_time_t t) { return is_valid(t) && (t.flags & CMT_NEG_INF); }
static int is_indef(cm_time_t t) { return is_valid(t) && (t.flags & CMT_INDEF); }
static cm_time_t indef(void) { cm_time_t t = {0, 0, CMT_VALID | CMT_INDEF, 0}; return t; }

static int mul_ok(i64 a, i64 b, i64 *o) {
    __int128 p = (__int128)a * b;
    if (p > (__int128)I64_MAX || p < (__int128)I64_MIN) return 0;
    *o = (i64)p;
    return 1;
}
cm_time_t CMTimeAdd(cm_time_t a, cm_time_t b);
cm_time_t CMTimeSubtract(cm_time_t a, cm_time_t b);
static int add_ok(i64 a, i64 b, i64 *o) {
    __int128 p = (__int128)a + b;
    if (p > (__int128)I64_MAX || p < (__int128)I64_MIN) return 0;
    *o = (i64)p;
    return 1;
}

cm_time_t CMTimeMake(i64 value, i32 timescale) {
    if (timescale <= 0) return T_BAD;
    cm_time_t t = {value, timescale, CMT_VALID, 0};
    return t;
}
cm_time_t CMTimeMakeWithSeconds(double seconds, i32 timescale) {
    if (timescale <= 0 || is_nan(seconds)) return T_BAD;
    if (is_inf(seconds)) return seconds > 0 ? kCMTimePositiveInfinity : kCMTimeNegativeInfinity;
    long double x = (long double)seconds * (long double)timescale;
    if (x > (long double)I64_MAX || x < (long double)I64_MIN) return T_BAD;
    long double ax = x < 0 ? -x : x;
    i64 whole = (i64)x;
    long double frac = ax - (long double)(whole < 0 ? -whole : whole);
    int rounded = frac > 0.0000000000001L;
    if (frac >= 0.5L) whole += x < 0 ? -1 : 1;
    cm_time_t t = {whole, timescale, CMT_VALID | (rounded ? CMT_ROUNDED : 0), 0};
    return t;
}
double CMTimeGetSeconds(cm_time_t t) {
    if (!is_valid(t) || is_indef(t)) return dnan();
    if (is_pos(t)) return dpos();
    if (is_neg(t)) return -dpos();
    if (t.timescale <= 0) return dnan();
    return (double)t.value / (double)t.timescale;
}

/* 1 metade para longe de zero, 2 para zero, 3 para longe de zero, 4 para −∞, 5 para +∞ */
cm_time_t CMTimeConvertScale(cm_time_t t, i32 scale, u32 method) {
    if (!is_num(t) || scale <= 0) {
        if (is_pos(t) || is_neg(t) || is_indef(t) || !is_valid(t)) return t;
        return T_BAD;
    }
    if (t.timescale == scale) return t;
    i64 den = t.timescale;
    i64 qa = t.value / den, ra = t.value % den;
    i64 q = qa * (i64)scale;
    i64 prod;
    if (!mul_ok(ra, scale, &prod)) return T_BAD;
    i64 q2 = prod / den, r = prod % den;
    if (!add_ok(q, q2, &q)) return T_BAD;
    int rounded = r != 0;
    if (r) {
        int neg = t.value < 0;
        i64 ar = r < 0 ? -r : r;
        switch (method) {
        case 2: break;
        case 3: q += neg ? -1 : 1; break;
        case 4: if (neg) q -= 1; break;
        case 5: if (!neg) q += 1; break;
        default:
            if (2 * ar >= den) q += neg ? -1 : 1;
        }
    }
    t.value = q;
    t.timescale = scale;
    if (rounded) t.flags |= CMT_ROUNDED;
    else t.flags &= ~CMT_ROUNDED;
    return t;
}

i32 CMTimeCompare(cm_time_t a, cm_time_t b) {
    if (!is_valid(a) || !is_valid(b) || is_indef(a) || is_indef(b)) return 0;
    if (is_pos(a) && is_pos(b)) return 0;
    if (is_neg(a) && is_neg(b)) return 0;
    if (is_pos(a) || is_neg(b)) return 1;
    if (is_neg(a) || is_pos(b)) return -1;
    if (a.epoch != b.epoch) return 0;
    cm_time_t d = CMTimeSubtract(a, b);
    if (!is_num(d)) return 0;
    return d.value < 0 ? -1 : d.value > 0 ? 1 : 0;
}

static cm_time_t num_bin(i64 value, i32 scale, i64 epoch, u32 extra) {
    if (scale <= 0) return T_BAD;
    cm_time_t t = {value, scale, CMT_VALID | extra, epoch};
    return t;
}
static i32 gcd_i(i32 a, i32 b) {
    if (a < 0) a = -a;
    if (b < 0) b = -b;
    while (b) { i32 t = a % b; a = b; b = t; }
    return a ? a : 1;
}
cm_time_t CMTimeAdd(cm_time_t a, cm_time_t b) {
    if (!is_valid(a) || !is_valid(b)) return T_BAD;
    if (is_indef(a) || is_indef(b)) return indef();
    if ((is_pos(a) && is_neg(b)) || (is_neg(a) && is_pos(b))) return T_BAD;
    if (is_pos(a) || is_pos(b)) return kCMTimePositiveInfinity;
    if (is_neg(a) || is_neg(b)) return kCMTimeNegativeInfinity;
    if (a.epoch != b.epoch) return T_BAD;
    if (a.timescale == b.timescale) {
        i64 v;
        if (!add_ok(a.value, b.value, &v)) return T_BAD;
        return num_bin(v, a.timescale, a.epoch, (a.flags | b.flags) & CMT_ROUNDED);
    }
    /* escalas diferentes: o resultado fica no mínimo múltiplo comum, sem reduzir (medido no CoreMedia do macOS 27.2:
     * 1736/600 + 1/1 = 2336/600, 1/4 + 1/6 = 5/12); acima de kCMTimeMaxTimescale, em 1/1000000000, arredondado */
    /* zero não muda a escala do outro: 0/2 + 1/1 = 1/1, 0/3 + 0/2 = 0/2; o bit de arredondado passa adiante */
    u32 rnd = (a.flags | b.flags) & CMT_ROUNDED;
    if (a.value == 0) return num_bin(b.value, b.timescale, a.epoch, rnd);
    if (b.value == 0) return num_bin(a.value, a.timescale, a.epoch, rnd);
    i64 av, bv, sum;
    i64 l = (i64)(a.timescale / gcd_i(a.timescale, b.timescale)) * b.timescale;
    if (l <= 2147483647) {
        i32 sc = (i32)l;
        if (!mul_ok(a.value, sc / a.timescale, &av) || !mul_ok(b.value, sc / b.timescale, &bv) || !add_ok(av, bv, &sum)) return T_BAD;
        return num_bin(sum, sc, a.epoch, rnd);
    }
    cm_time_t ca = CMTimeConvertScale(a, 1000000000, 1), cb = CMTimeConvertScale(b, 1000000000, 1);
    if (!is_num(ca) || !is_num(cb) || !add_ok(ca.value, cb.value, &sum)) return T_BAD;
    return num_bin(sum, 1000000000, a.epoch, (a.flags | b.flags | ca.flags | cb.flags) & CMT_ROUNDED);
}
cm_time_t CMTimeSubtract(cm_time_t a, cm_time_t b) {
    if (is_num(a) && is_num(b) && b.value == 0 && a.epoch == b.epoch) {   /* a - 0 = a, na escala de a */
        a.flags |= b.flags & CMT_ROUNDED;
        return a;
    }
    if (is_num(b) && b.value == I64_MIN) return T_BAD;
    if (is_num(b)) b.value = -b.value;
    else if (is_pos(b)) b = kCMTimeNegativeInfinity;
    else if (is_neg(b)) b = kCMTimePositiveInfinity;
    return CMTimeAdd(a, b);
}
cm_time_t CMTimeMultiply(cm_time_t t, i32 m) {
    if (!is_valid(t)) return T_BAD;
    if (is_indef(t)) return t;
    if (is_pos(t) || is_neg(t)) {
        if (m == 0) return T_BAD;
        if (m > 0) return t;
        return is_pos(t) ? kCMTimeNegativeInfinity : kCMTimePositiveInfinity;
    }
    i64 v;
    if (!mul_ok(t.value, m, &v)) return T_BAD;
    return num_bin(v, t.timescale, t.epoch, 0);
}
cm_time_t CMTimeMultiplyByFloat64(cm_time_t t, double m) {
    if (!is_valid(t) || is_nan(m)) return T_BAD;
    if (is_indef(t)) return t;
    if (is_pos(t) || is_neg(t)) {
        if (m == 0 || is_nan(m)) return T_BAD;
        int pos = is_pos(t);
        if (m < 0) pos = !pos;
        return pos ? kCMTimePositiveInfinity : kCMTimeNegativeInfinity;
    }
    if (is_inf(m)) return m > 0 ? (t.value < 0 ? kCMTimeNegativeInfinity : t.value > 0 ? kCMTimePositiveInfinity : T_BAD)
                               : (t.value < 0 ? kCMTimePositiveInfinity : t.value > 0 ? kCMTimeNegativeInfinity : T_BAD);
    return CMTimeMakeWithSeconds(CMTimeGetSeconds(t) * m, t.timescale);
}
cm_time_t CMTimeMultiplyByRatio(cm_time_t t, i32 mul, i32 div) {
    if (!is_valid(t) || div == 0) return T_BAD;
    if (is_indef(t)) return t;
    if (is_pos(t) || is_neg(t)) {
        if (mul == 0) return T_BAD;
        int pos = is_pos(t);
        if ((mul < 0) != (div < 0)) pos = !pos;
        return pos ? kCMTimePositiveInfinity : kCMTimeNegativeInfinity;
    }
    i64 v;
    if (!mul_ok(t.value, mul, &v)) return T_BAD;
    cm_time_t u = num_bin(v, t.timescale, t.epoch, 0);
    /* value * mul / div na escala atual: converte via escala * div no numerador já aplicado */
    i64 q = v / div, r = v % div;
    int neg = (v < 0) != (div < 0);
    i64 ar = r < 0 ? -r : r;
    i64 ad = div < 0 ? -(i64)div : div;
    if (ar && 2 * ar >= ad) q += neg ? -1 : 1;
    u.value = q;
    if (r) u.flags |= CMT_ROUNDED;
    return u;
}
cm_time_t CMTimeAbsoluteValue(cm_time_t t) {
    if (!is_valid(t)) return T_BAD;
    if (is_indef(t)) return t;
    if (is_neg(t)) return kCMTimePositiveInfinity;
    if (is_pos(t)) return t;
    if (t.value < 0) {
        if (t.value == I64_MIN) return T_BAD;
        t.value = -t.value;
    }
    return t;
}
cm_time_t CMTimeMinimum(cm_time_t a, cm_time_t b) {
    if (!is_valid(a) || !is_valid(b) || is_indef(a) || is_indef(b)) return T_BAD;
    if (is_num(a) && is_num(b) && a.epoch != b.epoch) return T_BAD;
    return CMTimeCompare(a, b) <= 0 ? a : b;
}
cm_time_t CMTimeMaximum(cm_time_t a, cm_time_t b) {
    if (!is_valid(a) || !is_valid(b) || is_indef(a) || is_indef(b)) return T_BAD;
    if (is_num(a) && is_num(b) && a.epoch != b.epoch) return T_BAD;
    return CMTimeCompare(a, b) >= 0 ? a : b;
}

cm_range_t CMTimeRangeMake(cm_time_t start, cm_time_t duration) {
    cm_range_t r = {T_BAD, T_BAD};
    if (!is_valid(start) || !is_num(duration) || duration.value < 0) return kCMTimeRangeInvalid;
    r.start = start;
    r.duration = duration;
    return r;
}
cm_time_t CMTimeRangeGetEnd(cm_range_t r) { return CMTimeAdd(r.start, r.duration); }
int CMTimeRangeContainsTime(cm_range_t r, cm_time_t t) {
    if (!is_valid(r.start) || !is_num(r.duration) || !is_valid(t)) return 0;
    if (CMTimeCompare(t, r.start) < 0) return 0;
    cm_time_t end = CMTimeRangeGetEnd(r);
    if (!is_valid(end)) return 0;
    return CMTimeCompare(t, end) < 0;
}
int CMTimeRangeContainsTimeRange(cm_range_t r, cm_range_t o) {
    if (!CMTimeRangeContainsTime(r, o.start)) return 0;
    cm_time_t end = CMTimeRangeGetEnd(o);
    if (!is_valid(end)) return 0;
    cm_time_t rend = CMTimeRangeGetEnd(r);
    return CMTimeCompare(end, rend) <= 0;
}
cm_range_t CMTimeRangeGetIntersection(cm_range_t a, cm_range_t b) {
    if (!is_valid(a.start) || !is_valid(b.start) || !is_num(a.duration) || !is_num(b.duration)) return kCMTimeRangeInvalid;
    cm_time_t as = a.start, ae = CMTimeRangeGetEnd(a), bs = b.start, be = CMTimeRangeGetEnd(b);
    if (!is_valid(ae) || !is_valid(be)) return kCMTimeRangeInvalid;
    cm_time_t s = CMTimeCompare(as, bs) >= 0 ? as : bs;
    cm_time_t e = CMTimeCompare(ae, be) <= 0 ? ae : be;
    if (CMTimeCompare(s, e) > 0) return kCMTimeRangeInvalid;
    cm_time_t d = CMTimeSubtract(e, s);
    if (!is_num(d) || d.value < 0) return kCMTimeRangeInvalid;
    return CMTimeRangeMake(s, d);
}
cm_time_t CMTimeClampToRange(cm_time_t t, cm_range_t r) {
    if (!is_valid(t) || !is_valid(r.start) || !is_num(r.duration)) return T_BAD;
    if (CMTimeCompare(t, r.start) < 0) return r.start;
    cm_time_t end = CMTimeRangeGetEnd(r);
    if (!is_valid(end)) return T_BAD;
    if (CMTimeCompare(t, end) > 0) return end;
    return t;
}

/* ---- relógio e timebase. O agora é injetável no teste; no sistema é mach_absolute_time. */
extern unsigned long long mach_absolute_time(void) __attribute__((weak));
static double host_now(void) {
    if (mach_absolute_time) return (double)mach_absolute_time() / 1e9;
    return 0;
}
static double (*g_now)(void) = host_now;
void cm_set_now(double (*fn)(void)) { g_now = fn ? fn : host_now; }

typedef struct cm_sync {
    int kind; /* 1 relógio, 2 timebase */
    struct cm_sync *source;
    double rate, anchor_src, anchor_tb;
    void **timers;
    double *timer_at;
    int nt, ct;
    int invalid;    /* CMClockInvalidate */
} cm_sync_t;

static void tb_note(const void *const *name, void *tb);
extern const void *kCMTimebaseNotification_TimeJumped __attribute__((weak));
extern const void *kCMTimebaseNotification_EffectiveRateChanged __attribute__((weak));
void dispatch_source_set_timer(void *src, unsigned long long start, unsigned long long interval, unsigned long long leeway) __attribute__((weak));
unsigned long long dispatch_time(unsigned long long when, long long delta) __attribute__((weak));
static double sync_seconds(cm_sync_t *s) {
    if (!s) return dnan();
    if (s->kind == 1) return g_now ? g_now() : 0;
    double src = sync_seconds(s->source);
    return s->anchor_tb + (src - s->anchor_src) * s->rate;
}
void *CMClockGetHostTimeClock(void) {
    static cm_sync_t host;
    host.kind = 1;
    host.rate = 1;
    return &host;
}
int CMAudioClockCreate(void *a, void **out) {
    (void)a;
    if (!out) return -12752;
    cm_sync_t *c = calloc(1, sizeof *c);
    if (!c) return -12752;
    c->kind = 1;
    c->rate = 1;
    *out = c;
    return 0;
}
cm_time_t CMClockGetTime(void *clock) {
    cm_sync_t *c = clock;
    if (!c || c->invalid) return T_BAD;
    return CMTimeMakeWithSeconds(sync_seconds(c), 1000000000);
}
int CMTimebaseCreateWithSourceClock(void *a, void *clock, void **out) {
    (void)a;
    if (!out || !clock) return -12752;
    cm_sync_t *t = calloc(1, sizeof *t);
    if (!t) return -12752;
    t->kind = 2;
    t->source = clock;
    t->rate = 1;
    t->anchor_src = sync_seconds(clock);
    t->anchor_tb = 0;
    *out = t;
    return 0;
}
double CMTimebaseGetRate(void *tb) { cm_sync_t *t = tb; return t && t->kind == 2 ? t->rate : 0; }
cm_time_t CMTimebaseGetTime(void *tb) {
    cm_sync_t *t = tb;
    if (!t || t->kind != 2) return T_BAD;
    return CMTimeMakeWithSeconds(sync_seconds(t), 1000000000);
}
int CMTimebaseSetRate(void *tb, double rate) {
    cm_sync_t *t = tb;
    if (!t || t->kind != 2 || is_nan(rate)) return -12752;
    double now = sync_seconds(t);
    double src = sync_seconds(t->source);
    t->anchor_tb = now;
    t->anchor_src = src;
    double was = t->rate;
    t->rate = rate;
    if (was != rate) tb_note(&kCMTimebaseNotification_EffectiveRateChanged ? &kCMTimebaseNotification_EffectiveRateChanged : 0, t);
    return 0;
}
int CMTimebaseSetTime(void *tb, cm_time_t time) {
    cm_sync_t *t = tb;
    if (!t || t->kind != 2 || !is_num(time)) return -12752;
    t->anchor_src = sync_seconds(t->source);
    t->anchor_tb = CMTimeGetSeconds(time);
    tb_note(&kCMTimebaseNotification_TimeJumped ? &kCMTimebaseNotification_TimeJumped : 0, t);
    return 0;
}
static int timer_slot(cm_sync_t *t, void *src, int make) {
    for (int i = 0; i < t->nt; i++) if (t->timers[i] == src) return i;
    if (!make) return -1;
    if (t->nt == t->ct) {
        int n = t->ct ? t->ct * 2 : 4;
        void **p = realloc(t->timers, (size_t)n * sizeof(void *));
        if (!p) return -1;
        t->timers = p;
        double *d = realloc(t->timer_at, (size_t)n * sizeof(double));
        if (!d) return -1;
        t->timer_at = d;
        t->ct = n;
    }
    t->timers[t->nt] = src;
    t->timer_at[t->nt] = dnan();
    return t->nt++;
}
int CMTimebaseAddTimerDispatchSource(void *tb, void *src) {
    cm_sync_t *t = tb;
    if (!t || t->kind != 2 || !src) return -12752;
    return timer_slot(t, src, 1) < 0 ? -12752 : 0;
}
int CMTimebaseRemoveTimerDispatchSource(void *tb, void *src) {
    cm_sync_t *t = tb;
    if (!t || t->kind != 2) return -12752;
    int i = timer_slot(t, src, 0);
    if (i < 0) return 0;
    t->timers[i] = t->timers[t->nt - 1];
    t->timer_at[i] = t->timer_at[t->nt - 1];
    t->nt--;
    return 0;
}
int CMTimebaseSetTimerDispatchSourceNextFireTime(void *tb, void *src, cm_time_t fire, u32 flags) {
    (void)flags;
    cm_sync_t *t = tb;
    if (!t || t->kind != 2 || !is_num(fire)) return -12752;
    int i = timer_slot(t, src, 0);
    if (i < 0) return -12752;
    t->timer_at[i] = CMTimeGetSeconds(fire);
    /* programa a fonte de dispatch pela distância no timebase / taxa (parada: nunca dispara) */
    double now = sync_seconds(t), when = t->timer_at[i];
    if (dispatch_source_set_timer && dispatch_time && t->rate > 0) {
        double wall = when > now ? (when - now) / t->rate : 0;
        dispatch_source_set_timer(src, dispatch_time(0, (long long)(wall * 1e9)), ~0ull, 0);
    } else if (dispatch_source_set_timer) dispatch_source_set_timer(src, ~0ull, ~0ull, 0);
    return 0;
}
double cm_timebase_timer_seconds(void *tb, void *src) {
    cm_sync_t *t = tb;
    if (!t) return dnan();
    int i = timer_slot(t, src, 0);
    return i < 0 ? dnan() : t->timer_at[i];
}
cm_time_t CMSyncConvertTime(cm_time_t time, void *from, void *to) {
    if (!is_num(time) || !from || !to) return !is_valid(time) ? T_BAD : time;
    double sec = CMTimeGetSeconds(time);
    /* o tempo numérico já está na linha do relógio de origem; expressa no destino pela diferença de agora */
    double delta = sync_seconds(to) - sync_seconds(from);
    return CMTimeMakeWithSeconds(sec + delta, time.timescale > 0 ? time.timescale : 1000000000);
}
double CMSyncGetRelativeRate(void *of, void *relative) {
    cm_sync_t *a = of, *b = relative;
    if (!a || !b) return dnan();
    double ra = a->kind == 2 ? a->rate : 1;
    double rb = b->kind == 2 ? b->rate : 1;
    if (rb == 0) return dnan();
    return ra / rb;
}

/* ---- CMBufferQueue: fila de CMBuffer (CMSampleBuffer, CVPixelBuffer ou qualquer CFType) com as callbacks de tempo,
 * duração, prontidão, comparação e tamanho (CMBufferCallbacks, versão 0 ou 1) ou os blocos equivalentes
 * (CMBufferHandlers). A fila retém cada buffer no Enqueue; o Dequeue passa essa referência para quem chama. */
const void *CFRetain(const void *o);
void CFRelease(const void *o);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
enum {
    BQ_ERR_ALLOC = -12760, BQ_ERR_PARAM = -12761, BQ_ERR_CALLBACKS = -12762, BQ_ERR_EOD = -12763, BQ_ERR_FULL = -12764,
    BQ_ERR_TRIGTIME = -12765, BQ_ERR_FROMTRIG = -12766, BQ_ERR_COND = -12767, BQ_ERR_TOKEN = -12768
};
#define BQ_MAGIC 0x42514d43u
#define BQ_TRIGS 16
/* CMBufferCallbacks: version, refcon, getDecodeTimeStamp, getPresentationTimeStamp, getDuration, isDataReady,
 * compare, dataBecameReadyNotification e, na versão 1, getSize */
typedef struct { u32 version; void *refcon; void *gd, *gp, *gdur, *ready, *compare; const void *note; void *gsize; } cm_qcb_t;
/* CMBufferHandlers: version, os mesmos papéis em blocos, a notificação e getSize */
typedef struct { unsigned long version; void *gd, *gp, *gdur, *ready, *compare; const void *note; void *gsize; } cm_qhd_t;
typedef struct {
    void *fn, *blk, *refcon;
    i32 cond;
    i64 threshold;
    cm_time_t time;
    int used, armed;
    cm_time_t last;     /* para os gatilhos de "PTS mínimo/máximo mudou" */
} cm_trig_t;
typedef struct {
    u32 magic;
    void **item;
    int n, cap;
    long capacity;      /* 0 = sem limite */
    cm_qcb_t cb;
    int blocks;         /* 1: os ponteiros de cb são blocos (CMBufferHandlers) */
    int eod, in_trig;
    void *val_fn, *val_ref, *val_blk;
    cm_trig_t trig[BQ_TRIGS];
} cm_q_t;
static cm_q_t *bq(void *p) { cm_q_t *q = p; return q && !((unsigned long)q & 7) && q->magic == BQ_MAGIC ? q : 0; }
#define BLK_FN(b) (((void **)(b))[2])
static cm_time_t q_time(cm_q_t *q, void *f, void *buf) {
    if (!f) return T_BAD;
    if (q->blocks) return ((cm_time_t (*)(void *, void *))BLK_FN(f))(f, buf);
    return ((cm_time_t (*)(void *, void *))f)(buf, q->cb.refcon);
}
static int q_ready(cm_q_t *q, void *buf) {
    void *f = q->cb.ready;
    if (!f) return 1;
    if (q->blocks) return ((unsigned char (*)(void *, void *))BLK_FN(f))(f, buf) != 0;
    return ((unsigned char (*)(void *, void *))f)(buf, q->cb.refcon) != 0;
}
static long q_cmp(cm_q_t *q, void *a, void *b) {
    void *f = q->cb.compare;
    if (q->blocks) return ((long (*)(void *, void *, void *))BLK_FN(f))(f, a, b);
    return ((long (*)(void *, void *, void *))f)(a, b, q->cb.refcon);
}
static size_t q_size(cm_q_t *q, void *buf) {
    void *f = q->cb.gsize;
    if (!f) return 0;
    if (q->blocks) return ((size_t (*)(void *, void *))BLK_FN(f))(f, buf);
    return ((size_t (*)(void *, void *))f)(buf, q->cb.refcon);
}
static void q_fire(cm_q_t *q, int reset);

int CMBufferQueueCreate(void *a, long capacity, const void *callbacks, void **out) {
    (void)a;
    if (!out || !callbacks) return BQ_ERR_PARAM;
    const cm_qcb_t *cb = callbacks;
    if (cb->version > 1) return BQ_ERR_CALLBACKS;
    cm_q_t *q = calloc(1, sizeof *q);
    if (!q) return BQ_ERR_ALLOC;
    q->magic = BQ_MAGIC;
    q->capacity = capacity > 0 ? capacity : 0;
    memcpy(&q->cb, cb, cb->version >= 1 ? sizeof q->cb : __builtin_offsetof(cm_qcb_t, gsize));
    for (int i = 0; i < BQ_TRIGS; i++) q->trig[i].last = T_BAD;
    *out = q;
    return 0;
}
static void *blk_dup(void *b) { return b ? _Block_copy(b) : 0; }
int CMBufferQueueCreateWithHandlers(void *a, long capacity, const void *handlers, void **out) {
    (void)a;
    if (!out || !handlers) return BQ_ERR_PARAM;
    const cm_qhd_t *h = handlers;
    if (h->version != 1) return BQ_ERR_CALLBACKS;
    cm_q_t *q = calloc(1, sizeof *q);
    if (!q) return BQ_ERR_ALLOC;
    q->magic = BQ_MAGIC;
    q->capacity = capacity > 0 ? capacity : 0;
    q->blocks = 1;
    q->cb.version = 1;
    q->cb.gd = blk_dup(h->gd); q->cb.gp = blk_dup(h->gp); q->cb.gdur = blk_dup(h->gdur);
    q->cb.ready = blk_dup(h->ready); q->cb.compare = blk_dup(h->compare); q->cb.gsize = blk_dup(h->gsize);
    q->cb.note = h->note;
    for (int i = 0; i < BQ_TRIGS; i++) q->trig[i].last = T_BAD;
    *out = q;
    return 0;
}
int CMBufferQueueEnqueue(void *q_, void *buf) {
    cm_q_t *q = bq(q_);
    if (!q || !buf) return BQ_ERR_PARAM;
    if (q->in_trig) return BQ_ERR_FROMTRIG;
    if (q->eod) return BQ_ERR_EOD;
    if (q->capacity && q->n >= q->capacity) return BQ_ERR_FULL;
    if (q->val_fn) { int rc = ((int (*)(void *, void *, void *))q->val_fn)(q, buf, q->val_ref); if (rc) return rc; }
    if (q->val_blk) { int rc = ((int (*)(void *, void *, void *))BLK_FN(q->val_blk))(q->val_blk, q, buf); if (rc) return rc; }
    if (q->n == q->cap) {
        int n = q->cap ? q->cap * 2 : 8;
        void **p = realloc(q->item, (size_t)n * sizeof(void *));
        if (!p) return BQ_ERR_ALLOC;
        q->item = p; q->cap = n;
    }
    int at = q->n;
    if (q->cb.compare) {
        at = 0;
        while (at < q->n && q_cmp(q, q->item[at], buf) <= 0) at++;
        memmove(q->item + at + 1, q->item + at, (size_t)(q->n - at) * sizeof(void *));
    }
    q->item[at] = (void *)CFRetain(buf);
    q->n++;
    q_fire(q, 0);
    return 0;
}
static void *q_take_head(cm_q_t *q) {
    void *b = q->item[0];
    memmove(q->item, q->item + 1, (size_t)(q->n - 1) * sizeof(void *));
    q->n--;
    q_fire(q, 0);
    return b;
}
void *CMBufferQueueDequeueAndRetain(void *q_) {
    cm_q_t *q = bq(q_);
    if (!q || !q->n || q->in_trig) return 0;
    return q_take_head(q);
}
/* só tira a cabeça se ela estiver pronta (isDataReady; sem a callback, sempre pronta) */
void *CMBufferQueueDequeueIfDataReadyAndRetain(void *q_) {
    cm_q_t *q = bq(q_);
    if (!q || !q->n || q->in_trig || !q_ready(q, q->item[0])) return 0;
    return q_take_head(q);
}
void *CMBufferQueueCopyHead(void *q_) {
    cm_q_t *q = bq(q_);
    return q && q->n ? (void *)CFRetain(q->item[0]) : 0;
}
static int q_reset(cm_q_t *q, void (*each)(void *, void *), void *refcon) {
    if (q->in_trig) return BQ_ERR_FROMTRIG;
    while (q->n) {
        void *b = q->item[--q->n];
        if (each) each(b, refcon);
        CFRelease(b);
    }
    q->eod = 0;
    q_fire(q, 1);
    return 0;
}
int CMBufferQueueReset(void *q_) { cm_q_t *q = bq(q_); return q ? q_reset(q, 0, 0) : BQ_ERR_PARAM; }
int CMBufferQueueResetWithCallback(void *q_, void (*cb)(void *buf, void *refcon), void *refcon) {
    cm_q_t *q = bq(q_);
    if (!q || !cb) return BQ_ERR_PARAM;
    /* a ordem da Apple é da cabeça para a cauda */
    if (q->in_trig) return BQ_ERR_FROMTRIG;
    for (int i = 0; i < q->n; i++) cb(q->item[i], refcon);
    return q_reset(q, 0, 0);
}
int CMBufferQueueCallForEachBuffer(void *q_, int (*cb)(void *buf, void *refcon), void *refcon) {
    cm_q_t *q = bq(q_);
    if (!q || !cb) return BQ_ERR_PARAM;
    for (int i = 0; i < q->n; i++) { int rc = cb(q->item[i], refcon); if (rc) return rc; }
    return 0;
}
int CMBufferQueueSetValidationCallback(void *q_, int (*cb)(void *queue, void *buf, void *refcon), void *refcon) {
    cm_q_t *q = bq(q_);
    if (!q || !cb) return BQ_ERR_PARAM;
    q->val_fn = (void *)cb; q->val_ref = refcon;
    return 0;
}
int CMBufferQueueSetValidationHandler(void *q_, void *handler) {
    cm_q_t *q = bq(q_);
    if (!q || !handler) return BQ_ERR_PARAM;
    if (q->val_blk) _Block_release(q->val_blk);
    q->val_blk = _Block_copy(handler);
    return 0;
}
int CMBufferQueueMarkEndOfData(void *q_) {
    cm_q_t *q = bq(q_);
    if (!q) return BQ_ERR_PARAM;
    if (q->in_trig) return BQ_ERR_FROMTRIG;
    q->eod = 1;
    q_fire(q, 0);
    return 0;
}
unsigned char CMBufferQueueContainsEndOfData(void *q_) { cm_q_t *q = bq(q_); return q && q->eod; }
unsigned char CMBufferQueueIsAtEndOfData(void *q_) { cm_q_t *q = bq(q_); return q && q->eod && q->n == 0; }
unsigned char CMBufferQueueIsEmpty(void *q_) { cm_q_t *q = bq(q_); return !q || q->n == 0; }
const void *CMBufferQueueGetCallbacksForUnsortedSampleBuffers(void);

/* soma das durações (getDuration); kCMTimeZero na fila vazia e kCMTimeInvalid sem a callback */
cm_time_t CMBufferQueueGetDuration(void *q_) {
    cm_q_t *q = bq(q_);
    if (!q || !q->cb.gdur) return T_BAD;
    cm_time_t s = CMTimeMake(0, 1);
    for (int i = 0; i < q->n; i++) {
        cm_time_t d = q_time(q, q->cb.gdur, q->item[i]);
        if (is_valid(d)) s = CMTimeAdd(s, d);
    }
    return s;
}
static cm_time_t q_extreme(cm_q_t *q, void *f, int want_max, int add_dur) {
    cm_time_t best = T_BAD;
    if (!q || !f) return best;
    for (int i = 0; i < q->n; i++) {
        cm_time_t t = q_time(q, f, q->item[i]);
        if (!is_valid(t)) continue;
        if (add_dur && q->cb.gdur) { cm_time_t d = q_time(q, q->cb.gdur, q->item[i]); if (is_valid(d)) t = CMTimeAdd(t, d); }
        if (!is_valid(best) || (want_max ? CMTimeCompare(t, best) > 0 : CMTimeCompare(t, best) < 0)) best = t;
    }
    return best;
}
cm_time_t CMBufferQueueGetMinPresentationTimeStamp(void *q_) { cm_q_t *q = bq(q_); return q ? q_extreme(q, q->cb.gp, 0, 0) : T_BAD; }
cm_time_t CMBufferQueueGetMaxPresentationTimeStamp(void *q_) { cm_q_t *q = bq(q_); return q ? q_extreme(q, q->cb.gp, 1, 0) : T_BAD; }
/* fim da apresentação: o maior PTS + duração entre os buffers */
cm_time_t CMBufferQueueGetEndPresentationTimeStamp(void *q_) { cm_q_t *q = bq(q_); return q ? q_extreme(q, q->cb.gp, 1, 1) : T_BAD; }
cm_time_t CMBufferQueueGetMinDecodeTimeStamp(void *q_) { cm_q_t *q = bq(q_); return q ? q_extreme(q, q->cb.gd, 0, 0) : T_BAD; }
cm_time_t CMBufferQueueGetFirstDecodeTimeStamp(void *q_) {
    cm_q_t *q = bq(q_);
    return q && q->n && q->cb.gd ? q_time(q, q->cb.gd, q->item[0]) : T_BAD;
}
/* o PTS da cabeça (a fila ordenada pelo compare já põe o menor na frente) */
cm_time_t CMBufferQueueGetFirstPresentationTimeStamp(void *q_) {
    cm_q_t *q = bq(q_);
    return q && q->n && q->cb.gp ? q_time(q, q->cb.gp, q->item[0]) : T_BAD;
}
size_t CMBufferQueueGetTotalSize(void *q_) {
    cm_q_t *q = bq(q_);
    size_t s = 0;
    for (int i = 0; q && i < q->n; i++) s += q_size(q, q->item[i]);
    return s;
}
long CMBufferQueueGetBufferCount(void *q_) { cm_q_t *q = bq(q_); return q ? q->n : 0; }
/* GetHead não transfere posse (o Dequeue é que passa a referência). */
void *CMBufferQueueGetHead(void *q_) { cm_q_t *q = bq(q_); return q && q->n ? q->item[0] : 0; }
unsigned long CMBufferQueueGetTypeID(void) { return 0x434D4104; }

/* ---- gatilhos (CMBufferQueueTriggerCondition) */
enum {
    CMQ_DUR_LT = 1, CMQ_DUR_LE = 2, CMQ_DUR_GT = 3, CMQ_DUR_GE = 4, CMQ_MINPTS_CHANGES = 5, CMQ_MAXPTS_CHANGES = 6,
    CMQ_DATA_READY = 7, CMQ_EOD = 8, CMQ_RESET = 9, CMQ_COUNT_LESS = 10, CMQ_COUNT_GREATER = 11, CMQ_DUR_GE_COUNT_GT = 12
};
static int q_cond(cm_q_t *q, cm_trig_t *g) {
    cm_time_t d;
    switch (g->cond) {
    case CMQ_DUR_LT: d = CMBufferQueueGetDuration(q); return is_valid(d) && CMTimeCompare(d, g->time) < 0;
    case CMQ_DUR_LE: d = CMBufferQueueGetDuration(q); return is_valid(d) && CMTimeCompare(d, g->time) <= 0;
    case CMQ_DUR_GT: d = CMBufferQueueGetDuration(q); return is_valid(d) && CMTimeCompare(d, g->time) > 0;
    case CMQ_DUR_GE: d = CMBufferQueueGetDuration(q); return is_valid(d) && CMTimeCompare(d, g->time) >= 0;
    case CMQ_DATA_READY: return q->n > 0 && q_ready(q, q->item[0]);
    case CMQ_EOD: return q->eod && q->n == 0;
    case CMQ_COUNT_LESS: return q->n < g->threshold;
    case CMQ_COUNT_GREATER: return q->n > g->threshold;
    case CMQ_DUR_GE_COUNT_GT: d = CMBufferQueueGetDuration(q); return is_valid(d) && CMTimeCompare(d, g->time) >= 0 && q->n > g->threshold;
    default: return 0;
    }
}
static void q_call(cm_q_t *q, cm_trig_t *g) {
    q->in_trig = 1;
    if (g->fn) ((void (*)(void *, void *))g->fn)(g->refcon, g);
    else if (g->blk) ((void (*)(void *, void *))BLK_FN(g->blk))(g->blk, g);
    q->in_trig = 0;
}
static int same_time(cm_time_t a, cm_time_t b) { return is_valid(a) == is_valid(b) && (!is_valid(a) || CMTimeCompare(a, b) == 0); }
static void q_fire(cm_q_t *q, int reset) {
    for (int i = 0; i < BQ_TRIGS; i++) {
        cm_trig_t *g = &q->trig[i];
        if (!g->used) continue;
        if (g->cond == CMQ_RESET) { if (reset) q_call(q, g); continue; }
        if (g->cond == CMQ_MINPTS_CHANGES || g->cond == CMQ_MAXPTS_CHANGES) {
            cm_time_t t = q_extreme(q, q->cb.gp, g->cond == CMQ_MAXPTS_CHANGES, 0);
            if (!same_time(t, g->last)) { g->last = t; q_call(q, g); }
            continue;
        }
        int now = q_cond(q, g);
        if (now && !g->armed) q_call(q, g);
        g->armed = now;
    }
}
static int q_install(cm_q_t *q, void *fn, void *blk, void *refcon, i32 cond, cm_time_t time, i64 threshold, void **token) {
    if (!q || (!fn && !blk)) return BQ_ERR_PARAM;
    if (cond < CMQ_DUR_LT || cond > CMQ_DUR_GE_COUNT_GT) return BQ_ERR_COND;
    int needs_time = cond <= CMQ_DUR_GE || cond == CMQ_DUR_GE_COUNT_GT;
    if (needs_time && (!is_num(time) || time.epoch != 0)) return BQ_ERR_TRIGTIME;
    for (int i = 0; i < BQ_TRIGS; i++) {
        cm_trig_t *g = &q->trig[i];
        if (g->used) continue;
        g->fn = fn; g->blk = blk ? _Block_copy(blk) : 0; g->refcon = refcon; g->cond = cond;
        g->time = time; g->threshold = threshold; g->used = 1;
        g->armed = q_cond(q, g);
        g->last = cond == CMQ_MINPTS_CHANGES || cond == CMQ_MAXPTS_CHANGES ? q_extreme(q, q->cb.gp, cond == CMQ_MAXPTS_CHANGES, 0) : T_BAD;
        if (token) *token = g;
        return 0;
    }
    return BQ_ERR_ALLOC;
}
int CMBufferQueueInstallTrigger(void *q_, void (*fn)(void *, void *), void *refcon, i32 cond, cm_time_t time, void **token) {
    return q_install(bq(q_), (void *)fn, 0, refcon, cond, time, 0, token);
}
int CMBufferQueueInstallTriggerWithIntegerThreshold(void *q_, void (*fn)(void *, void *), void *refcon, i32 cond, long threshold, void **token) {
    if (cond != CMQ_COUNT_LESS && cond != CMQ_COUNT_GREATER) return BQ_ERR_COND;
    return q_install(bq(q_), (void *)fn, 0, refcon, cond, T_BAD, threshold, token);
}
int CMBufferQueueInstallTriggerHandler(void *q_, i32 cond, cm_time_t time, void **token, void *handler) {
    return q_install(bq(q_), 0, handler, 0, cond, time, 0, token);
}
int CMBufferQueueInstallTriggerHandlerWithIntegerThreshold(void *q_, i32 cond, long threshold, void **token, void *handler) {
    if (cond != CMQ_COUNT_LESS && cond != CMQ_COUNT_GREATER) return BQ_ERR_COND;
    return q_install(bq(q_), 0, handler, 0, cond, T_BAD, threshold, token);
}
static cm_trig_t *q_token(cm_q_t *q, void *token) {
    for (int i = 0; q && token && i < BQ_TRIGS; i++) if (&q->trig[i] == token && q->trig[i].used) return &q->trig[i];
    return 0;
}
int CMBufferQueueRemoveTrigger(void *q_, void *token) {
    cm_q_t *q = bq(q_);
    cm_trig_t *g = q_token(q, token);
    if (!q) return BQ_ERR_PARAM;
    if (!g) return BQ_ERR_TOKEN;
    if (g->blk) _Block_release(g->blk);
    memset(g, 0, sizeof *g);
    g->last = T_BAD;
    return 0;
}
/* o estado atual da condição; para "mudou"/"reset" não há estado: falso */
unsigned char CMBufferQueueTestTrigger(void *q_, void *token) {
    cm_q_t *q = bq(q_);
    cm_trig_t *g = q_token(q, token);
    return g ? (unsigned char)q_cond(q, g) : 0;
}

/* callbacks prontas para CMSampleBuffer: tempos e duração de entrada ou de saída, prontidão e tamanho total */
cm_time_t CMSampleBufferGetDecodeTimeStamp(void *s);
cm_time_t CMSampleBufferGetPresentationTimeStamp(void *s);
cm_time_t CMSampleBufferGetDuration(void *s);
cm_time_t CMSampleBufferGetOutputDecodeTimeStamp(void *s);
cm_time_t CMSampleBufferGetOutputPresentationTimeStamp(void *s);
cm_time_t CMSampleBufferGetOutputDuration(void *s);
unsigned char CMSampleBufferDataIsReady(void *s);
size_t CMSampleBufferGetTotalSampleSize(void *s);
static cm_time_t sb_gd(void *b, void *r) { (void)r; return CMSampleBufferGetDecodeTimeStamp(b); }
static cm_time_t sb_gp(void *b, void *r) { (void)r; return CMSampleBufferGetPresentationTimeStamp(b); }
static cm_time_t sb_gdur(void *b, void *r) { (void)r; return CMSampleBufferGetDuration(b); }
static cm_time_t sb_ogd(void *b, void *r) { (void)r; return CMSampleBufferGetOutputDecodeTimeStamp(b); }
static cm_time_t sb_ogp(void *b, void *r) { (void)r; return CMSampleBufferGetOutputPresentationTimeStamp(b); }
static cm_time_t sb_ogdur(void *b, void *r) { (void)r; return CMSampleBufferGetOutputDuration(b); }
static unsigned char sb_ready(void *b, void *r) { (void)r; return CMSampleBufferDataIsReady(b); }
static size_t sb_size(void *b, void *r) { (void)r; return CMSampleBufferGetTotalSampleSize(b); }
static long sb_cmp_opts(void *a, void *b, void *r) {
    (void)r;
    i32 c = CMTimeCompare(CMSampleBufferGetOutputPresentationTimeStamp(a), CMSampleBufferGetOutputPresentationTimeStamp(b));
    return c < 0 ? -1 : c > 0 ? 1 : 0;
}
const void *CMBufferQueueGetCallbacksForUnsortedSampleBuffers(void) {
    static const cm_qcb_t cb = {1, 0, (void *)sb_gd, (void *)sb_gp, (void *)sb_gdur, (void *)sb_ready, 0, 0, (void *)sb_size};
    return &cb;
}
const void *CMBufferQueueGetCallbacksForSampleBuffersSortedByOutputPTS(void) {
    static const cm_qcb_t cb = {1, 0, (void *)sb_ogd, (void *)sb_ogp, (void *)sb_ogdur, (void *)sb_ready, (void *)sb_cmp_opts, 0, (void *)sb_size};
    return &cb;
}
/* ---- CMTimeRange: igualdade, construção pelo fim e mapeamento entre faixas ---- */
int CMTimeRangeEqual(cm_range_t a, cm_range_t b) {
    return is_valid(a.start) == is_valid(b.start) && is_valid(a.duration) == is_valid(b.duration) &&
           CMTimeCompare(a.start, b.start) == 0 && CMTimeCompare(a.duration, b.duration) == 0;
}
cm_range_t CMTimeRangeFromTimeToTime(cm_time_t start, cm_time_t end) {
    return CMTimeRangeMake(start, CMTimeSubtract(end, start));
}
/* t' = to.start + (t - from.start) * to.duration / from.duration, na escala de to.start */
cm_time_t CMTimeMapTimeFromRangeToRange(cm_time_t t, cm_range_t from, cm_range_t to) {
    double fd = CMTimeGetSeconds(from.duration), td = CMTimeGetSeconds(to.duration);
    if (!is_num(t) || !is_num(from.start) || !is_num(to.start) || fd == 0 || is_nan(fd) || is_nan(td)) return indef();
    double off = CMTimeGetSeconds(CMTimeSubtract(t, from.start)) * td / fd;
    i32 scale = to.start.timescale > 0 ? to.start.timescale : (to.duration.timescale > 0 ? to.duration.timescale : 600);
    return CMTimeAdd(to.start, CMTimeMakeWithSeconds(off, scale));
}
cm_time_t CMTimeMapDurationFromRangeToRange(cm_time_t d, cm_range_t from, cm_range_t to) {
    double fd = CMTimeGetSeconds(from.duration), td = CMTimeGetSeconds(to.duration);
    if (!is_num(d) || fd == 0 || is_nan(fd) || is_nan(td)) return indef();
    i32 scale = to.duration.timescale > 0 ? to.duration.timescale : (d.timescale > 0 ? d.timescale : 600);
    return CMTimeMakeWithSeconds(CMTimeGetSeconds(d) * td / fd, scale);
}
/* tempo do relógio do host a partir de unidades do mach_absolute_time */
cm_time_t CMClockMakeHostTimeFromSystemUnits(unsigned long long units) {
    /* o mach_timebase_info do mOS é 1/1 (nanossegundos) */
    return CMTimeMake((i64)units, 1000000000);
}

typedef struct { i32 width, height; } cm_dim_t;
cm_dim_t cm_presentation_dimensions(i32 w, i32 h, int par_n, int par_d, int clean_w, int clean_h, int use_par, int use_clean) {
    cm_dim_t d = {w, h};
    if (use_clean && clean_w > 0 && clean_h > 0) { d.width = clean_w; d.height = clean_h; }
    if (use_par && par_n > 0 && par_d > 0) d.width = (i32)((i64)d.width * par_n / par_d);
    return d;
}
int cm_copy_asbd(const void *src, int has, void *dst, unsigned n) {
    if (!has || !src || !dst || n < 40) return -12710;
    memcpy(dst, src, 40);
    return 0;
}
int cm_timing_copy(const cm_timing_t *src, long nsrc, cm_timing_t *dst, long ndst, long *need) {
    if (need) *need = nsrc;
    if (!src || nsrc < 0) return -12743;
    if (!dst) return 0;
    if (ndst < nsrc) return -12743;
    memcpy(dst, src, (size_t)nsrc * sizeof *src);
    return 0;
}
/* Nome antigo (macOS 10.8–12) do CMTimebaseCreateWithSourceClock; mesma semântica. */
int CMTimebaseCreateWithMasterClock(void *a, void *clock, void **out) { return CMTimebaseCreateWithSourceClock(a, clock, out); }
int CMTimebaseCreateWithMasterTimebase(void *a, void *master, void **out) { return CMTimebaseCreateWithSourceClock(a, master, out); }

/* ---- lacunas do corpus: união de intervalos, tempo de relógio/timebase, mestre, âncora explícita */
cm_range_t CMTimeRangeGetUnion(cm_range_t a, cm_range_t b) {
    cm_time_t ae = CMTimeRangeGetEnd(a), be = CMTimeRangeGetEnd(b);
    cm_time_t s = CMTimeCompare(a.start, b.start) <= 0 ? a.start : b.start, e = CMTimeCompare(ae, be) >= 0 ? ae : be;
    cm_range_t r = {s, CMTimeSubtract(e, s)};
    return r;
}
cm_time_t CMSyncGetTime(void *clock_or_timebase) {
    cm_sync_t *c = clock_or_timebase;
    if (!c) return T_BAD;
    return CMTimeMakeWithSeconds(sync_seconds(c), 1000000000);
}
void *CMTimebaseGetMaster(void *tb) { cm_sync_t *t = tb; return t && t->kind == 2 ? t->source : 0; }
cm_time_t CMTimebaseGetTimeWithTimeScale(void *tb, i32 scale, u32 method) {
    cm_sync_t *t = tb;
    if (!t || t->kind != 2) return T_BAD;
    return CMTimeConvertScale(CMTimeMakeWithSeconds(sync_seconds(t), 1000000000), scale, method);
}
/* rate e âncora juntos: o timebase vale timebase_time quando a fonte vale source_time */
int CMTimebaseSetRateAndAnchorTime(void *tb, double rate, cm_time_t timebase_time, cm_time_t source_time) {
    cm_sync_t *t = tb;
    if (!t || t->kind != 2 || is_nan(rate) || !is_num(timebase_time) || !is_num(source_time)) return -12752;
    t->rate = rate;
    t->anchor_tb = CMTimeGetSeconds(timebase_time);
    t->anchor_src = CMTimeGetSeconds(source_time);
    return 0;
}
/* timers de CFRunLoop: o disparo é marcado no relógio de parede pela distância no timebase / rate */
double CFAbsoluteTimeGetCurrent(void);
void CFRunLoopTimerSetNextFireDate(void *timer, double date);
void CFRunLoopAddTimer(void *rl, void *timer, const void *mode);
extern const void *kCFRunLoopCommonModes;
int CMTimebaseAddTimer(void *tb, void *timer, void *runloop) {
    cm_sync_t *t = tb;
    if (!t || t->kind != 2 || !timer) return -12752;
    if (timer_slot(t, timer, 1) < 0) return -12752;
    if (runloop) CFRunLoopAddTimer(runloop, timer, kCFRunLoopCommonModes);
    CFRunLoopTimerSetNextFireDate(timer, 1e300);   /* parado até SetTimerNextFireTime */
    return 0;
}
int CMTimebaseRemoveTimer(void *tb, void *timer) {
    int rc = CMTimebaseRemoveTimerDispatchSource(tb, timer);
    if (!rc && timer) CFRunLoopTimerSetNextFireDate(timer, 1e300);
    return rc;
}
int CMTimebaseSetTimerNextFireTime(void *tb, void *timer, cm_time_t fire, u32 flags) {
    int rc = CMTimebaseSetTimerDispatchSourceNextFireTime(tb, timer, fire, flags);
    if (rc) return rc;
    cm_sync_t *t = tb;
    double now = sync_seconds(t), when = CMTimeGetSeconds(fire);
    double wall = t->rate > 0 && when >= now ? (when - now) / t->rate : t->rate > 0 ? 0 : 1e300;
    CFRunLoopTimerSetNextFireDate(timer, wall >= 1e299 ? 1e300 : CFAbsoluteTimeGetCurrent() + wall);
    return 0;
}

/* ---- CMTime com época, dobra num intervalo e CMTimeMapping (só valores; dicionário e descrição em cm_tempo_cf.c) */
cm_time_t CMTimeMakeWithEpoch(i64 value, i32 timescale, i64 epoch) {
    cm_time_t t = CMTimeMake(value, timescale);
    if (is_valid(t)) t.epoch = epoch;
    return t;
}
/* start + ((t - start) mod duration), na escala comum: serve tanto para tempos antes quanto depois do intervalo */
cm_time_t CMTimeFoldIntoRange(cm_time_t t, cm_range_t r) {
    if (!is_num(t) || !is_num(r.start) || !is_num(r.duration) || r.duration.value <= 0) return T_BAD;
    cm_time_t off = CMTimeSubtract(t, r.start);
    if (!is_num(off)) return T_BAD;
    i32 sc = off.timescale > r.duration.timescale ? off.timescale : r.duration.timescale;
    cm_time_t a = CMTimeConvertScale(off, sc, 0), d = CMTimeConvertScale(r.duration, sc, 0);
    if (!is_num(a) || !is_num(d) || d.value <= 0) return T_BAD;
    i64 m = a.value % d.value;
    if (m < 0) m += d.value;
    return CMTimeAdd(r.start, CMTimeMake(m, sc));
}
typedef struct { cm_range_t source, target; } cm_mapping_t;
const cm_mapping_t kCMTimeMappingInvalid = {{{0, 0, 0, 0}, {0, 0, 0, 0}}, {{0, 0, 0, 0}, {0, 0, 0, 0}}};
/* a duração tem de ter época 0; senão aquele lado fica inválido (como no CoreMedia) */
static cm_range_t range_epoch0(cm_range_t r) { return r.duration.epoch == 0 ? r : kCMTimeRangeInvalid; }
cm_mapping_t CMTimeMappingMake(cm_range_t source, cm_range_t target) {
    cm_mapping_t m = {range_epoch0(source), range_epoch0(target)};
    return m;
}
cm_mapping_t CMTimeMappingMakeEmpty(cm_range_t target) {
    cm_mapping_t m = {kCMTimeRangeInvalid, range_epoch0(target)};
    return m;
}

/* ---- relógios e timebases: identidade de tipo, cadeia de fontes, âncora, troca de fonte e notificações.
 * As notificações vão para o CMNotificationCenter padrão (cm_notificacao.c); são fracas para o teste de host. */
extern const void *kCMTimebaseNotification_SourceWillChange __attribute__((weak));
extern const void *kCMTimebaseNotification_SourceDidChange __attribute__((weak));
void *CMNotificationCenterGetDefaultLocalCenter(void) __attribute__((weak));
int CMNotificationCenterPostNotification(void *center, const void *name, const void *object, const void *payload) __attribute__((weak));
static void tb_note(const void *const *name, void *tb) {
    if (!name || !*name || !CMNotificationCenterGetDefaultLocalCenter || !CMNotificationCenterPostNotification) return;
    CMNotificationCenterPostNotification(CMNotificationCenterGetDefaultLocalCenter(), *name, tb, 0);
}
#define TB_NOTE(n, tb) tb_note(&n ? &n : 0, tb)
static cm_sync_t *as_tb(void *p) { cm_sync_t *t = p; return t && t->kind == 2 ? t : 0; }
static cm_sync_t *as_clock(void *p) { cm_sync_t *c = p; return c && c->kind == 1 ? c : 0; }
unsigned long CMClockGetTypeID(void) { return 0x434D4105; }
unsigned long CMTimebaseGetTypeID(void) { return 0x434D4106; }
const void *CFRetain(const void *o);

/* Get*: sem retenção; Copy*: +1 (relógios e timebases do mOS não têm contagem: CFRetain/CFRelease neles é inócuo) */
void *CMTimebaseCopySource(void *tb) { cm_sync_t *t = as_tb(tb); return t && t->source ? (void *)CFRetain(t->source) : 0; }
void *CMTimebaseCopySourceClock(void *tb) { cm_sync_t *t = as_tb(tb); return t && as_clock(t->source) ? (void *)CFRetain(t->source) : 0; }
void *CMTimebaseCopySourceTimebase(void *tb) { cm_sync_t *t = as_tb(tb); return t && as_tb(t->source) ? (void *)CFRetain(t->source) : 0; }
static cm_sync_t *ultimate_clock(cm_sync_t *s) {
    for (int guard = 0; s && s->kind == 2 && guard < 64; guard++) s = s->source;
    return s && s->kind == 1 ? s : 0;
}
void *CMTimebaseCopyUltimateSourceClock(void *tb) { cm_sync_t *c = as_tb(tb) ? ultimate_clock(tb) : 0; return c ? (void *)CFRetain(c) : 0; }
void *CMTimebaseCopyMaster(void *tb) { return CMTimebaseCopySource(tb); }
void *CMTimebaseCopyMasterClock(void *tb) { return CMTimebaseCopySourceClock(tb); }
void *CMTimebaseCopyMasterTimebase(void *tb) { return CMTimebaseCopySourceTimebase(tb); }
void *CMTimebaseCopyUltimateMasterClock(void *tb) { return CMTimebaseCopyUltimateSourceClock(tb); }
void *CMTimebaseGetMasterClock(void *tb) { cm_sync_t *t = as_tb(tb); return t && as_clock(t->source) ? t->source : 0; }
void *CMTimebaseGetMasterTimebase(void *tb) { cm_sync_t *t = as_tb(tb); return t && as_tb(t->source) ? t->source : 0; }
void *CMTimebaseGetUltimateMasterClock(void *tb) { return as_tb(tb) ? ultimate_clock(tb) : 0; }
int CMTimebaseCreateWithSourceTimebase(void *a, void *source, void **out) {
    if (!out || !as_tb(source)) return -12748;
    return CMTimebaseCreateWithSourceClock(a, source, out);
}
/* taxa efetiva: o produto das taxas da cadeia até o relógio */
double CMTimebaseGetEffectiveRate(void *tb) {
    cm_sync_t *t = as_tb(tb);
    double r = 1;
    if (!t) return 0;
    for (int guard = 0; t && t->kind == 2 && guard < 64; guard++, t = t->source) r *= t->rate;
    return r;
}
int CMTimebaseGetTimeAndRate(void *tb, cm_time_t *time, double *rate) {
    cm_sync_t *t = as_tb(tb);
    if (!t) return -12748;
    if (time) *time = CMTimeMakeWithSeconds(sync_seconds(t), 1000000000);
    if (rate) *rate = t->rate;
    return 0;
}
/* âncora sem mudar a taxa: o timebase vale timebaseTime quando a fonte vale immediateSourceTime */
int CMTimebaseSetAnchorTime(void *tb, cm_time_t timebase_time, cm_time_t source_time) {
    cm_sync_t *t = as_tb(tb);
    if (!t) return -12748;
    if (!is_num(timebase_time) || !is_num(source_time)) return -12749;
    t->anchor_tb = CMTimeGetSeconds(timebase_time);
    t->anchor_src = CMTimeGetSeconds(source_time);
    TB_NOTE(kCMTimebaseNotification_TimeJumped, t);
    return 0;
}
/* troca de fonte preservando o tempo atual do timebase */
static int tb_set_source(cm_sync_t *t, cm_sync_t *src) {
    if (!t || !src) return -12748;
    for (cm_sync_t *s = src; s; s = s->kind == 2 ? s->source : 0) if (s == t) return -12749;   /* ciclo */
    if (t->source == src) return 0;
    TB_NOTE(kCMTimebaseNotification_SourceWillChange, t);
    double now = sync_seconds(t);
    t->source = src;
    t->anchor_src = sync_seconds(src);
    t->anchor_tb = now;
    TB_NOTE(kCMTimebaseNotification_SourceDidChange, t);
    TB_NOTE(kCMTimebaseNotification_EffectiveRateChanged, t);
    return 0;
}
int CMTimebaseSetSourceClock(void *tb, void *clock) { return as_clock(clock) ? tb_set_source(as_tb(tb), clock) : -12748; }
int CMTimebaseSetSourceTimebase(void *tb, void *src) { return as_tb(src) ? tb_set_source(as_tb(tb), src) : -12748; }
int CMTimebaseSetMasterClock(void *tb, void *clock) { return CMTimebaseSetSourceClock(tb, clock); }
int CMTimebaseSetMasterTimebase(void *tb, void *src) { return CMTimebaseSetSourceTimebase(tb, src); }
/* as notificações saem na hora (síncronas): não há nada pendente para esperar */
int CMTimebaseNotificationBarrier(void *tb) { return as_tb(tb) ? 0 : -12748; }
void CFRunLoopTimerSetNextFireDate(void *timer, double date);
double CFAbsoluteTimeGetCurrent(void);
int CMTimebaseSetTimerToFireImmediately(void *tb, void *timer) {
    cm_sync_t *t = as_tb(tb);
    if (!t || !timer) return -12748;
    int i = timer_slot(t, timer, 0);
    if (i < 0) return -12749;
    t->timer_at[i] = sync_seconds(t);
    CFRunLoopTimerSetNextFireDate(timer, CFAbsoluteTimeGetCurrent());
    return 0;
}
int CMTimebaseSetTimerDispatchSourceToFireImmediately(void *tb, void *src) {
    cm_sync_t *t = as_tb(tb);
    if (!t || !src) return -12748;
    int i = timer_slot(t, src, 0);
    if (i < 0) return -12749;
    t->timer_at[i] = sync_seconds(t);
    if (dispatch_source_set_timer) dispatch_source_set_timer(src, 0 /* DISPATCH_TIME_NOW */, ~0ull /* DISPATCH_TIME_FOREVER */, 0);
    return 0;
}

/* relógio: âncora (qualquer par simultâneo serve), invalidação, deriva e padrão de início */
int CMClockGetAnchorTime(void *clock, cm_time_t *clock_time, cm_time_t *ref_time) {
    cm_sync_t *c = as_clock(clock);
    if (!c || !clock_time || !ref_time) return -12745;
    cm_time_t now = CMClockGetTime(c);
    *clock_time = now;
    *ref_time = CMClockGetTime(CMClockGetHostTimeClock());
    return 0;
}
void CMClockInvalidate(void *clock) { cm_sync_t *c = as_clock(clock); if (c && c != CMClockGetHostTimeClock()) c->invalid = 1; }
/* todo relógio do mOS conta pelo mesmo mach_absolute_time: não há deriva entre eles */
unsigned char CMClockMightDrift(void *a, void *b) { (void)a; (void)b; return 0; }
unsigned char CMSyncMightDrift(void *a, void *b) {
    cm_sync_t *x = a, *y = b;
    if (!x || !y) return 0;
    return CMClockMightDrift(ultimate_clock(x), ultimate_clock(y));
}
static double sync_eff_rate(cm_sync_t *s) {
    double r = 1;
    for (int guard = 0; s && s->kind == 2 && guard < 64; guard++, s = s->source) r *= s->rate;
    return r;
}
int CMSyncGetRelativeRateAndAnchorTime(void *of, void *rel, double *rate, cm_time_t *of_anchor, cm_time_t *rel_anchor) {
    cm_sync_t *a = of, *b = rel;
    if (!a || !b) return -12752;
    double rb = sync_eff_rate(b);
    if (rate) *rate = rb != 0 ? sync_eff_rate(a) / rb : dnan();
    if (of_anchor) *of_anchor = CMTimeMakeWithSeconds(sync_seconds(a), 1000000000);
    if (rel_anchor) *rel_anchor = CMTimeMakeWithSeconds(sync_seconds(b), 1000000000);
    return 0;
}
/* o relógio do host não tem padrão de início preferido (isso é de relógio de hardware de vídeo) */
int CMClockGetPreferredStartTimePattern(void *clock, cm_time_t *start, cm_time_t *host_start, cm_time_t *delta) {
    if (!as_clock(clock)) return -12746;
    if (start) *start = T_BAD;
    if (host_start) *host_start = T_BAD;
    if (delta) *delta = T_BAD;
    return -12756;   /* kCMClockError_UnsupportedOperation */
}
unsigned char CMClockImplementsGetPreferredStartTimePattern(void *clock) { (void)clock; return 0; }
/* genlock: o mOS não tem entrada de genlock; o relógio segue o host, como o CoreMedia faz sem sinal travado */
void *CMClockCreateGenlockClock(void) {
    void *c = 0;
    return CMAudioClockCreate(0, &c) == 0 ? c : 0;
}
unsigned char CMIsAnyDisplaySynchronizedToLockedGenlockSignal(void) { return 0; }
