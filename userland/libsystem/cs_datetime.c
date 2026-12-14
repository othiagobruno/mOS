/*
 * mOS libSystem — tempo do CarbonCore (CoreServices):
 *   DriverServices.h  AbsoluteTime (unidades do mach_absolute_time), Nanoseconds e Duration e as somas entre eles;
 *   UTCUtils.h        UTCDateTime/LocalDateTime (segundos desde 1/1/1904 + fração de 1/65536) e as conversões;
 *   Timer.h           Time Manager: InsTime/InsXTime/PrimeTime/RmvTime e as versões *TimeTask.
 * AbsoluteTime e Nanoseconds são UnsignedWide (8 bytes, devolvidos em registrador como um u64).
 * Duration: positivo = milissegundos, negativo = microssegundos, 0x7FFFFFFF = para sempre.
 * As tarefas do Time Manager rodam numa thread própria do processo, como no Mac OS X (não há interrupção): quando o
 * prazo vence, a rotina tmAddr recebe o TMTask. tmCount de PrimeTime segue a mesma regra de Duration.
 */
#include "sys.h"
#include "libc.h"

typedef i32 OSStatus;
typedef short OSErr;
typedef i32 Duration;
typedef u64 AbsoluteTime;
typedef u64 Nanoseconds;
typedef u32 OptionBits;
#define kDurationForever 0x7fffffff
#define EPOCH_1904 2082844800LL

typedef struct { u32 numer, denom; } timebase_t;
int mach_timebase_info(timebase_t *t);
unsigned long long mach_absolute_time(void);
int gettimeofday(void *tv, void *tz);
int settimeofday(const void *tv, const void *tz);
struct tm_ { int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst; long tm_gmtoff; const char *tm_zone; };
struct tm_ *localtime_r(const long *t, struct tm_ *out);

/* ======================================================================== DriverServices */
static timebase_t tb(void) {
    static timebase_t t;
    if (!t.denom) { timebase_t x = {1, 1}; if (mach_timebase_info(&x) || !x.numer || !x.denom) { x.numer = x.denom = 1; } t = x; }
    return t;
}
/* a * n / d sem estourar no meio */
static u64 muldiv(u64 a, u64 n, u64 d) {
    if (n == d) return a;
    u64 q = a / d, r = a % d;                                       /* n e d têm 32 bits: r * n cabe em 64 */
    if (q && n > ~0ULL / q) return ~0ULL;
    return q * n + r * n / d;
}
Nanoseconds AbsoluteToNanoseconds(AbsoluteTime t) { timebase_t b = tb(); return muldiv(t, b.numer, b.denom); }
AbsoluteTime NanosecondsToAbsolute(Nanoseconds ns) { timebase_t b = tb(); return muldiv(ns, b.denom, b.numer); }
Nanoseconds DurationToNanoseconds(Duration d) {
    if (d == kDurationForever) return ~0ULL;
    if (d > 0) return (u64)d * 1000000ULL;
    return (u64)(-(i64)d) * 1000ULL;
}
/* microssegundos (negativos) quando cabem, senão milissegundos, como AbsoluteToDuration */
Duration NanosecondsToDuration(Nanoseconds ns) {
    if (ns == ~0ULL) return kDurationForever;
    u64 us = ns / 1000ULL;
    if (us < 0x7fffffffULL) return -(i32)us;
    u64 ms = us / 1000ULL;
    return ms >= 0x7fffffffULL ? kDurationForever : (i32)ms;
}
AbsoluteTime DurationToAbsolute(Duration d) {
    if (d == kDurationForever) return ~0ULL;
    return NanosecondsToAbsolute(DurationToNanoseconds(d));
}
AbsoluteTime AddAbsoluteToAbsolute(AbsoluteTime a, AbsoluteTime b) { u64 r = a + b; return r < a ? ~0ULL : r; }
AbsoluteTime SubAbsoluteFromAbsolute(AbsoluteTime left, AbsoluteTime right) { return left - right; }
AbsoluteTime AddDurationToAbsolute(Duration d, AbsoluteTime t) {
    if (d == kDurationForever) return ~0ULL;
    u64 a = DurationToAbsolute(d);
    u64 r = t + a;
    return r < t ? ~0ULL : r;
}
AbsoluteTime SubDurationFromAbsolute(Duration d, AbsoluteTime t) { return t - DurationToAbsolute(d); }
AbsoluteTime AddNanosecondsToAbsolute(Nanoseconds ns, AbsoluteTime t) { u64 r = t + NanosecondsToAbsolute(ns); return r < t ? ~0ULL : r; }
AbsoluteTime SubNanosecondsFromAbsolute(Nanoseconds ns, AbsoluteTime t) { return t - NanosecondsToAbsolute(ns); }
/* diferença left - right; negativa (right depois de left) vira 0 */
Duration AbsoluteDeltaToDuration(AbsoluteTime left, AbsoluteTime right) {
    if (left <= right) return 0;
    return NanosecondsToDuration(AbsoluteToNanoseconds(left - right));
}
Nanoseconds AbsoluteDeltaToNanoseconds(AbsoluteTime left, AbsoluteTime right) {
    if (left <= right) return 0;
    return AbsoluteToNanoseconds(left - right);
}

/* ======================================================================== UTCUtils */
#pragma pack(push, 2)
typedef struct { u16 highSeconds; u32 lowSeconds; u16 fraction; } UTCDateTime;
typedef UTCDateTime LocalDateTime;
#pragma pack(pop)
_Static_assert(sizeof(UTCDateTime) == 8, "UTCDateTime");
enum { kUTCUnderflowErr = -8850, kUTCOverflowErr = -8851, kIllegalClockValueErr = -8852, paramErr = -50, permErr = -54 };

/* segundos desde 1904 (48 bits) + fração de 1/65536 */
static void put_dt(UTCDateTime *o, i64 s1904, u32 frac16) {
    o->highSeconds = (u16)((u64)s1904 >> 32);
    o->lowSeconds = (u32)s1904;
    o->fraction = (u16)frac16;
}
static i64 dt_secs(const UTCDateTime *d) { return (i64)((u64)d->highSeconds << 32 | d->lowSeconds); }
static long gmtoff_at(long unix_secs) {
    struct tm_ t;
    memset(&t, 0, sizeof t);
    return localtime_r(&unix_secs, &t) ? t.tm_gmtoff : 0;
}
OSStatus GetUTCDateTime(UTCDateTime *utc, OptionBits options) {
    (void)options;
    if (!utc) return paramErr;
    struct { long sec; int usec; } tv = {0, 0};
    gettimeofday(&tv, 0);
    put_dt(utc, (i64)tv.sec + EPOCH_1904, (u32)(((u64)tv.usec << 16) / 1000000ULL));
    return 0;
}
OSStatus SetUTCDateTime(const UTCDateTime *utc, OptionBits options) {
    (void)options;
    if (!utc) return paramErr;
    i64 s = dt_secs(utc) - EPOCH_1904;
    if (s < 0) return kUTCUnderflowErr;
    struct { long sec; int usec; } tv = {(long)s, (int)(((u64)utc->fraction * 1000000ULL) >> 16)};
    return settimeofday(&tv, 0) ? permErr : 0;   /* mudar o relógio exige root, como no macOS */
}
OSStatus ConvertUTCToLocalDateTime(const UTCDateTime *utc, LocalDateTime *local) {
    if (!utc || !local) return paramErr;
    i64 s = dt_secs(utc);
    i64 r = s + gmtoff_at((long)(s - EPOCH_1904));
    if (r < 0) return kUTCUnderflowErr;
    if ((u64)r >> 48) return kUTCOverflowErr;
    put_dt(local, r, utc->fraction);
    return 0;
}
OSStatus ConvertLocalToUTCDateTime(const LocalDateTime *local, UTCDateTime *utc) {
    if (!utc || !local) return paramErr;
    i64 s = dt_secs(local);
    long off = gmtoff_at((long)(s - EPOCH_1904));
    off = gmtoff_at((long)(s - EPOCH_1904 - off));                 /* o deslocamento vale no instante UTC */
    i64 r = s - off;
    if (r < 0) return kUTCUnderflowErr;
    if ((u64)r >> 48) return kUTCOverflowErr;
    put_dt(utc, r, local->fraction);
    return 0;
}
OSStatus GetLocalDateTime(LocalDateTime *local, OptionBits options) {
    UTCDateTime u;
    OSStatus st = GetUTCDateTime(&u, options);
    return st ? st : ConvertUTCToLocalDateTime(&u, local);
}
OSStatus SetLocalDateTime(const LocalDateTime *local, OptionBits options) {
    UTCDateTime u;
    OSStatus st = ConvertLocalToUTCDateTime(local, &u);
    return st ? st : SetUTCDateTime(&u, options);
}
/* relógio clássico de 32 bits (segundos desde 1904) */
OSStatus ConvertLocalTimeToUTC(u32 localSeconds, u32 *utcSeconds) {
    if (!utcSeconds) return paramErr;
    LocalDateTime l = {0, localSeconds, 0};
    UTCDateTime u;
    OSStatus st = ConvertLocalToUTCDateTime(&l, &u);
    if (st) return st;
    if (u.highSeconds) return kUTCOverflowErr;
    *utcSeconds = u.lowSeconds;
    return 0;
}
OSStatus ConvertUTCToLocalTime(u32 utcSeconds, u32 *localSeconds) {
    if (!localSeconds) return paramErr;
    UTCDateTime u = {0, utcSeconds, 0};
    LocalDateTime l;
    OSStatus st = ConvertUTCToLocalDateTime(&u, &l);
    if (st) return st;
    if (l.highSeconds) return kUTCOverflowErr;
    *localSeconds = l.lowSeconds;
    return 0;
}

/* ======================================================================== Time Manager */
typedef struct TMTask TMTask;
typedef void (*TimerProcPtr)(TMTask *tmTaskPtr);
struct TMTask { void *qLink; short qType; TimerProcPtr tmAddr; long tmCount, tmWakeUp, tmReserved; };
#define kTMTaskActive 0x8000                                         /* bit alto de qType: tarefa armada */
TimerProcPtr NewTimerUPP(TimerProcPtr userRoutine) { return userRoutine; }
void DisposeTimerUPP(TimerProcPtr userUPP) { (void)userUPP; }
void InvokeTimerUPP(TMTask *tmTaskPtr, TimerProcPtr userUPP) { if (userUPP) userUPP(tmTaskPtr); }

int pthread_create(unsigned long *t, const void *attr, void *(*fn)(void *), void *arg);
int pthread_detach(unsigned long t);
int pthread_mutex_init(void *m, const void *a);
int pthread_mutex_lock(void *m);
int pthread_mutex_unlock(void *m);
int pthread_cond_init(void *c, const void *a);
int pthread_cond_wait(void *c, void *m);
int pthread_cond_signal(void *c);
int pthread_cond_timedwait_relative_np(void *c, void *m, const void *ts);

/* tarefas instaladas: o prazo (em ns do mach_absolute_time convertido) fica aqui, não no TMTask */
typedef struct tm_ent { struct tm_ent *next; TMTask *t; u64 due; int armed, ext; u64 primed_at; } tm_ent;
static tm_ent *g_tm;
static u8 g_tm_m[64], g_tm_c[48];
static int g_tm_started;
static volatile int g_tm_init;
static u64 now_ns(void) { return AbsoluteToNanoseconds(mach_absolute_time()); }
static void tm_lock(void) {
    if (!__atomic_load_n(&g_tm_init, __ATOMIC_ACQUIRE)) {
        static volatile int once;
        if (!__atomic_exchange_n(&once, 1, __ATOMIC_SEQ_CST)) {
            pthread_mutex_init(g_tm_m, 0); pthread_cond_init(g_tm_c, 0);
            __atomic_store_n(&g_tm_init, 1, __ATOMIC_RELEASE);
        } else while (!__atomic_load_n(&g_tm_init, __ATOMIC_ACQUIRE)) { }
    }
    pthread_mutex_lock(g_tm_m);
}
static void tm_unlock(void) { pthread_mutex_unlock(g_tm_m); }
static tm_ent *tm_find(TMTask *t) { for (tm_ent *e = g_tm; e; e = e->next) if (e->t == t) return e; return 0; }
static void *tm_thread(void *arg) {
    (void)arg;
    tm_lock();
    for (;;) {
        u64 now = now_ns(), next = ~0ULL;
        tm_ent *fire = 0;
        for (tm_ent *e = g_tm; e; e = e->next) {
            if (!e->armed) continue;
            if (e->due <= now) { fire = e; break; }
            if (e->due < next) next = e->due;
        }
        if (fire) {
            TMTask *t = fire->t;
            fire->armed = 0;
            t->qType &= (short)~kTMTaskActive;
            t->tmCount = 0;
            TimerProcPtr p = t->tmAddr;
            tm_unlock();
            if (p) p(t);                                            /* a rotina pode chamar PrimeTime de novo */
            tm_lock();
            continue;
        }
        if (next == ~0ULL) { pthread_cond_wait(g_tm_c, g_tm_m); continue; }
        u64 d = next - now;
        struct { long sec, nsec; } ts = {(long)(d / 1000000000ULL), (long)(d % 1000000000ULL)};
        pthread_cond_timedwait_relative_np(g_tm_c, g_tm_m, &ts);
    }
    return 0;
}
static OSErr tm_install(TMTask *t, int ext) {
    if (!t) return -50;
    tm_lock();
    tm_ent *e = tm_find(t);
    if (!e) {
        e = calloc(1, sizeof *e);
        if (!e) { tm_unlock(); return -108; }
        e->t = t; e->next = g_tm; g_tm = e;
    }
    e->ext = ext; e->armed = 0;
    t->qType &= (short)~kTMTaskActive;
    if (ext) t->tmWakeUp = 0;
    if (!g_tm_started) {
        unsigned long th;
        if (!pthread_create(&th, 0, tm_thread, 0)) { pthread_detach(th); g_tm_started = 1; }
    }
    tm_unlock();
    return 0;
}
static OSErr tm_prime(TMTask *t, long count) {
    if (!t) return -50;
    tm_lock();
    tm_ent *e = tm_find(t);
    if (!e) { tm_unlock(); return -50; }
    u64 now = now_ns();
    u64 d = count >= 0 ? (u64)count * 1000000ULL : (u64)(-(i64)count) * 1000ULL;
    /* InsXTime com tmWakeUp já definido: o prazo conta a partir do vencimento anterior (sem acumular atraso) */
    u64 base = (e->ext && t->tmWakeUp && e->due) ? e->due : now;
    e->due = base + d;
    e->primed_at = now;
    e->armed = 1;
    t->tmWakeUp = (long)(e->due / 1000000ULL) | 1;
    t->qType |= kTMTaskActive;
    pthread_cond_signal(g_tm_c);
    tm_unlock();
    return 0;
}
/* tira da lista; tmCount fica com o tempo que faltava (negativo = µs, como no Mac) */
static OSErr tm_remove(TMTask *t) {
    if (!t) return -50;
    tm_lock();
    for (tm_ent **pp = &g_tm; *pp; pp = &(*pp)->next) {
        tm_ent *e = *pp;
        if (e->t != t) continue;
        u64 now = now_ns();
        if (e->armed && e->due > now) {
            u64 us = (e->due - now) / 1000ULL;
            t->tmCount = us > 0x7fffffffULL ? (long)((e->due - now) / 1000000ULL) : -(long)us;
        } else t->tmCount = 0;
        t->qType &= (short)~kTMTaskActive;
        *pp = e->next;
        free(e);
        tm_unlock();
        return 0;
    }
    tm_unlock();
    return -50;
}
void InsTime(void *tmTaskPtr) { tm_install(tmTaskPtr, 0); }
void InsXTime(void *tmTaskPtr) { tm_install(tmTaskPtr, 1); }
OSErr InstallTimeTask(void *tmTaskPtr) { return tm_install(tmTaskPtr, 0); }
OSErr InstallXTimeTask(void *tmTaskPtr) { return tm_install(tmTaskPtr, 1); }
void PrimeTime(void *tmTaskPtr, long count) { tm_prime(tmTaskPtr, count); }
OSErr PrimeTimeTask(void *tmTaskPtr, long count) { return tm_prime(tmTaskPtr, count); }
void RmvTime(void *tmTaskPtr) { tm_remove(tmTaskPtr); }
OSErr RemoveTimeTask(void *tmTaskPtr) { return tm_remove(tmTaskPtr); }
