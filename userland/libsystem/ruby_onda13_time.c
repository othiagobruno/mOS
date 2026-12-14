/*
 * mOS libSystem — Ruby.framework (onda 13): Time. Segundos desde a época em 64 bits mais nanossegundos, em hora local
 * (pelo localtime_r do libSystem), em UTC ou com deslocamento fixo. Time.now/at/new/utc/local, aritmética com
 * Integer/Float/Rational, Comparable, strftime com flags e largura, os formatos do time.rb (iso8601, xmlschema,
 * httpdate, rfc2822 e os parsers correspondentes, mais um Time.parse para as formas numéricas comuns) e a API C
 * rb_time_*. Código original do mOS.
 */
#include "ruby_onda13.h"

VALUE rb_cTime;
int rb_scan_args(int argc, const VALUE *argv, const char *fmt, ...);
VALUE rb_rational_num(VALUE r);
VALUE rb_rational_den(VALUE r);
void rb_enc_copy(VALUE dst, VALUE src);
#define NS 1000000000LL
#define INT_MAX_ 2147483647

typedef struct {
    long long sec;
    long nsec;
    int mode;      /* 0 local, 1 UTC, 2 deslocamento fixo */
    long off;      /* segundos a leste de UTC (modo 2; nos outros é calculado) */
    int tm_ok;
    rb13_tm_t tm;
    char zone[16];
} tdata;
static size_t time_size(const void *p) { (void)p; return sizeof(tdata); }
static const rb_data_type_t time_type = {"time", {NULL, RUBY_DEFAULT_FREE, time_size, {0, 0}}, NULL, NULL, 0};
static tdata *get_t(VALUE v) { return rb_check_typeddata(v, &time_type); }
static int is_time(VALUE v) { return !SPECIAL_CONST_P(v) && BUILTIN_TYPE(v) == T_DATA && rb_typeddata_is_kind_of(v, &time_type); }

static void calc_tm(tdata *t) {
    if (t->tm_ok) return;
    long s = (long)t->sec;
    memset(&t->tm, 0, sizeof t->tm);
    if (t->mode == 1) {
        gmtime_r(&s, &t->tm);
        t->off = 0;
        strcpy(t->zone, "UTC");
    } else if (t->mode == 2) {
        long ls = s + t->off;
        gmtime_r(&ls, &t->tm);
        t->tm.tm_gmtoff = t->off;
        t->tm.tm_isdst = 0;
        t->zone[0] = 0;
    } else {
        localtime_r(&s, &t->tm);
        t->off = t->tm.tm_gmtoff;
        if (t->tm.tm_zone) {
            strncpy(t->zone, t->tm.tm_zone, sizeof t->zone - 1);
            t->zone[sizeof t->zone - 1] = 0;
        } else t->zone[0] = 0;
    }
    t->tm_ok = 1;
}
static VALUE time_alloc(VALUE klass) {
    tdata *t = ruby_xcalloc(1, sizeof *t);
    return rb_data_typed_object_wrap(klass, t, &time_type);
}
static VALUE time_make(VALUE klass, long long sec, long nsec, int mode, long off) {
    while (nsec < 0) { nsec += NS; sec--; }
    while (nsec >= NS) { nsec -= NS; sec++; }
    VALUE v = time_alloc(klass);
    tdata *t = DATA_PTR(v);
    t->sec = sec;
    t->nsec = nsec;
    t->mode = mode;
    t->off = off;
    return v;
}
static VALUE time_dup_mode(VALUE orig, long long sec, long nsec) {
    tdata *o = get_t(orig);
    return time_make(rb_obj_class(orig), sec, nsec, o->mode, o->off);
}

/* número (Integer, Float, Rational ou qualquer coisa com floor) -> segundos + nanossegundos */
static void num_split(VALUE v, long long *sec, long *nsec) {
    if (FIXNUM_P(v)) { *sec = FIX2LONG(v); *nsec = 0; return; }
    if (FLOAT_P(v)) {
        double d = rb_float_value(v);
        if (d != d || d > 9.2e18 || d < -9.2e18) rb_raise(rb_eFloatDomainError, "%s", d != d ? "NaN" : d > 0 ? "Infinity" : "-Infinity");
        double fl = __builtin_floor(d);
        *sec = (long long)fl;
        double frac = (d - fl) * 1e9;
        *nsec = (long)(frac + 0.5 > 999999999.0 ? 999999999.0 : frac);
        return;
    }
    if (TYPE_P(v, T_BIGNUM)) rb_raise(rb_eRangeError, "bignum too big to convert into `time_t'");
    if (TYPE_P(v, T_STRING) || NIL_P(v) || v == Qtrue || v == Qfalse || is_time(v))
        rb_raise(rb_eTypeError, "can't convert %s into an exact number", NIL_P(v) ? "nil" : rb_obj_classname(v));
    if (!rb_respond_to(v, rb_intern("floor"))) rb_raise(rb_eTypeError, "can't convert %s into an exact number", rb_obj_classname(v));
    VALUE fl = rb_funcall(v, rb_intern("floor"), 0);
    VALUE frac = rb_funcall(rb_funcall(v, rb_intern("-"), 1, fl), rb_intern("*"), 1, LONG2NUM(1000000000L));
    *sec = NUM2LONG(fl);
    *nsec = NUM2LONG(rb_funcall(frac, rb_intern("floor"), 0));
}

/* deslocamento: Integer em segundos, "+HH:MM", "+HH:MM:SS", "+HHMM", "UTC", "Z", "A".."Z" militar */
static int utc_name(VALUE z) {
    if (!STRING_P(z)) return 0;
    const char *s = RSTRING_PTR(z);
    long n = RSTRING_LEN(z);
    return (n == 3 && !memcmp(s, "UTC", 3)) || (n == 1 && s[0] == 'Z');
}
static int parse_off_str(const char *s, long n, long *off) {
    if (n == 1 && s[0] >= 'A' && s[0] <= 'Z' && s[0] != 'J') {
        int c = s[0];
        if (c == 'Z') { *off = 0; return 1; }
        if (c < 'J') *off = (c - 'A' + 1) * 3600;
        else if (c <= 'M') *off = (c - 'A') * 3600;
        else if (c <= 'Y') *off = -(c - 'N' + 1) * 3600;
        return 1;
    }
    if (n < 3 || (s[0] != '+' && s[0] != '-')) return 0;
    int sign = s[0] == '-' ? -1 : 1;
    int h, m = 0, sec = 0;
    #define D2(p) (((p)[0] - '0') * 10 + ((p)[1] - '0'))
    #define ISD(c) ((c) >= '0' && (c) <= '9')
    if (n == 3 && ISD(s[1]) && ISD(s[2])) h = D2(s + 1);
    else if (n == 5 && ISD(s[1]) && ISD(s[2]) && ISD(s[3]) && ISD(s[4])) { h = D2(s + 1); m = D2(s + 3); }
    else if (n == 6 && s[3] == ':' && ISD(s[1]) && ISD(s[2]) && ISD(s[4]) && ISD(s[5])) { h = D2(s + 1); m = D2(s + 4); }
    else if (n == 9 && s[3] == ':' && s[6] == ':' && ISD(s[7]) && ISD(s[8])) { h = D2(s + 1); m = D2(s + 4); sec = D2(s + 7); }
    else return 0;
    if (h > 23 || m > 59 || sec > 59) return 0;
    *off = sign * (h * 3600 + m * 60 + sec);
    return 1;
}
static long off_arg(VALUE z) {
    long off;
    if (STRING_P(z)) {
        if (utc_name(z)) return 0;
        if (parse_off_str(RSTRING_PTR(z), RSTRING_LEN(z), &off)) return off;
        rb_raise(rb_eArgError, "\"+HH:MM\" or \"-HH:MM\" expected for utc_offset");
    }
    long long s;
    long ns;
    num_split(rb_to_int(z), &s, &ns);
    if (s <= -86400 || s >= 86400) rb_raise(rb_eArgError, "utc_offset out of range");
    return (long)s;
}

/* ------------------------------------------------------------------ construção */
VALUE rb_time_nano_new(long sec, long nsec) { return time_make(rb_cTime, sec, nsec, 0, 0); }
VALUE rb_time_new(long sec, long usec) {
    long long s = sec + usec / 1000000;
    long u = usec % 1000000;
    return time_make(rb_cTime, s, u * 1000, 0, 0);
}
VALUE rb_time_timespec_new(const struct rb13_timespec *ts, int offset) {
    if (offset == INT_MAX_) return time_make(rb_cTime, ts->tv_sec, ts->tv_nsec, 0, 0);
    if (offset == INT_MAX_ - 1) return time_make(rb_cTime, ts->tv_sec, ts->tv_nsec, 1, 0);
    if (offset <= -86400 || offset >= 86400) rb_raise(rb_eArgError, "utc_offset out of range");
    return time_make(rb_cTime, ts->tv_sec, ts->tv_nsec, 2, offset);
}
VALUE rb_time_num_new(VALUE timev, VALUE off) {
    long long s;
    long ns;
    num_split(timev, &s, &ns);
    if (NIL_P(off)) return time_make(rb_cTime, s, ns, 0, 0);
    if (STRING_P(off) && utc_name(off)) return time_make(rb_cTime, s, ns, 1, 0);
    return time_make(rb_cTime, s, ns, 2, off_arg(off));
}
void rb_timespec_now(struct rb13_timespec *ts) { clock_gettime(0, ts); }
static VALUE time_s_now(int argc, const VALUE *argv, VALUE klass) {
    (void)argc; (void)argv;
    struct rb13_timespec ts;
    rb_timespec_now(&ts);
    return time_make(klass, ts.tv_sec, ts.tv_nsec, 0, 0);
}
static VALUE time_s_at(int argc, const VALUE *argv, VALUE klass) {
    rb13_check_arity(argc, 1, 3);
    long long s;
    long ns;
    if (argc == 1 && is_time(argv[0])) {
        tdata *o = get_t(argv[0]);
        return time_make(klass, o->sec, o->nsec, o->mode, o->off);
    }
    num_split(argv[0], &s, &ns);
    if (argc >= 2) {
        double mul = 1000.0;   /* microssegundos por padrão */
        if (argc == 3) {
            ID u = rb_sym2id(rb_to_symbol(argv[2]));
            const char *n = rb_id2name(u);
            if (!strcmp(n, "millisecond")) mul = 1e6;
            else if (!strcmp(n, "usec") || !strcmp(n, "microsecond")) mul = 1000.0;
            else if (!strcmp(n, "nsec") || !strcmp(n, "nanosecond")) mul = 1.0;
            else rb_raise(rb_eArgError, "unexpected unit: %s", n);
        }
        VALUE sub = argv[1];
        if (FIXNUM_P(sub)) {
            long long add = (long long)FIX2LONG(sub) * (long long)mul;
            s += add / NS;
            ns += (long)(add % NS);
        } else {
            VALUE nsv = rb_funcall(sub, rb_intern("*"), 1, rb_float_new(mul));
            long long s2;
            long ns2;
            num_split(nsv, &s2, &ns2);
            s += s2 / NS;
            ns += (long)(s2 % NS);
        }
    }
    return time_make(klass, s, ns, 0, 0);
}

static int month_arg(VALUE v) {
    static const char *mon[] = {"jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec"};
    if (STRING_P(v)) {
        const char *s = RSTRING_PTR(v);
        if (RSTRING_LEN(v) == 3) {
            for (int i = 0; i < 12; i++) {
                int ok = 1;
                for (int k = 0; k < 3; k++) if ((s[k] | 0x20) != mon[i][k]) ok = 0;
                if (ok) return i + 1;
            }
        }
        return (int)NUM2LONG(rb_str_to_inum(v, 10, 0));
    }
    return NUM2INT(rb_to_int(v));
}
static long int_arg(VALUE v) {
    if (STRING_P(v)) return NUM2LONG(rb_str_to_inum(v, 10, 0));
    return NUM2LONG(rb_to_int(v));
}
typedef struct { long year; int mon, mday, hour, min, sec; long nsec; } civil;
static void civil_from_args(int argc, const VALUE *argv, civil *c) {
    c->year = argc > 0 ? int_arg(argv[0]) : 2000;
    c->mon = argc > 1 && !NIL_P(argv[1]) ? month_arg(argv[1]) : 1;
    c->mday = argc > 2 && !NIL_P(argv[2]) ? (int)int_arg(argv[2]) : 1;
    c->hour = argc > 3 && !NIL_P(argv[3]) ? (int)int_arg(argv[3]) : 0;
    c->min = argc > 4 && !NIL_P(argv[4]) ? (int)int_arg(argv[4]) : 0;
    c->sec = 0;
    c->nsec = 0;
    if (argc > 5 && !NIL_P(argv[5])) {
        VALUE sv = argv[5];
        if (STRING_P(sv)) sv = rb_funcall(sv, rb_intern("to_r"), 0);
        long long s;
        long ns;
        num_split(sv, &s, &ns);
        c->sec = (int)s;
        c->nsec = ns;
    }
    if (c->mon < 1 || c->mon > 12) rb_raise(rb_eArgError, "mon out of range");
    if (c->mday < 1 || c->mday > 31) rb_raise(rb_eArgError, "mday out of range");
    if (c->hour < 0 || c->hour > 24) rb_raise(rb_eArgError, "hour out of range");
    if (c->min < 0 || c->min > 59) rb_raise(rb_eArgError, "min out of range");
    if (c->sec < 0 || c->sec > 60) rb_raise(rb_eArgError, "sec out of range");
    if (c->hour == 24 && (c->min || c->sec || c->nsec)) rb_raise(rb_eArgError, "hour out of range");
}
static void civil_to_tm(const civil *c, rb13_tm_t *tm) {
    memset(tm, 0, sizeof *tm);
    tm->tm_year = (int32_t)(c->year - 1900);
    tm->tm_mon = c->mon - 1;
    tm->tm_mday = c->mday;
    tm->tm_hour = c->hour;
    tm->tm_min = c->min;
    tm->tm_sec = c->sec;
    tm->tm_isdst = -1;
}
/* dias desde 1970-01-01 no calendário gregoriano proléptico */
static long long days_from_civil(long long y, int m, int d) {
    y -= m <= 2;
    long long era = (y >= 0 ? y : y - 399) / 400;
    long long yoe = y - era * 400;
    long long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
static long long civil_utc_secs(const civil *c) {
    return days_from_civil(c->year, c->mon, c->mday) * 86400LL + c->hour * 3600 + c->min * 60 + c->sec;
}
static VALUE time_local_civil(VALUE klass, const civil *c) {
    rb13_tm_t tm;
    civil_to_tm(c, &tm);
    long s = mktime(&tm);
    if (s == -1 && !(c->year == 1969 && c->mon == 12 && c->mday == 31)) {
        /* fora do alcance do mktime: conta em UTC e aplica o deslocamento local de agora */
        long now = 0;
        rb13_tm_t lt;
        localtime_r(&now, &lt);
        s = (long)(civil_utc_secs(c) - lt.tm_gmtoff);
    }
    return time_make(klass, s, c->nsec, 0, 0);
}
static VALUE time_initialize(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 0, 7);
    tdata *t = get_t(self);
    if (argc == 0) {
        struct rb13_timespec ts;
        rb_timespec_now(&ts);
        t->sec = ts.tv_sec;
        t->nsec = ts.tv_nsec;
        t->mode = 0;
        t->tm_ok = 0;
        return self;
    }
    civil c;
    civil_from_args(argc > 6 ? 6 : argc, argv, &c);
    VALUE tmp;
    if (argc == 7 && !NIL_P(argv[6])) {
        if (utc_name(argv[6])) {
            t->sec = civil_utc_secs(&c);
            t->mode = 1;
            t->off = 0;
        } else {
            long off = off_arg(argv[6]);
            t->sec = civil_utc_secs(&c) - off;
            t->mode = 2;
            t->off = off;
        }
        t->nsec = c.nsec;
    } else {
        tmp = time_local_civil(rb_cTime, &c);
        tdata *o = get_t(tmp);
        t->sec = o->sec;
        t->nsec = o->nsec;
        t->mode = 0;
    }
    t->tm_ok = 0;
    return self;
}
/* Time.utc(ano, mês, dia, hora, min, seg, usec) ou a forma de 10 argumentos do to_a */
static void civil_from_utc_args(int argc, const VALUE *argv, civil *c) {
    rb13_check_arity(argc, 1, 10);
    if (argc == 10) {
        VALUE a[6] = {argv[5], argv[4], argv[3], argv[2], argv[1], argv[0]};
        civil_from_args(6, a, c);
        return;
    }
    civil_from_args(argc > 6 ? 6 : argc, argv, c);
    if (argc == 7 && !NIL_P(argv[6])) {
        long long s;
        long ns;
        VALUE us = argv[6];
        if (STRING_P(us)) us = rb_str_to_inum(us, 10, 0);
        num_split(rb_funcall(us, rb_intern("*"), 1, INT2FIX(1000)), &s, &ns);
        c->nsec += (long)s;
    }
}
static VALUE time_s_utc(int argc, const VALUE *argv, VALUE klass) {
    civil c;
    civil_from_utc_args(argc, argv, &c);
    return time_make(klass, civil_utc_secs(&c), c.nsec, 1, 0);
}
static VALUE time_s_local(int argc, const VALUE *argv, VALUE klass) {
    civil c;
    civil_from_utc_args(argc, argv, &c);
    return time_local_civil(klass, &c);
}

/* ------------------------------------------------------------------ leitura */
#define TM(self) (calc_tm(get_t(self)), &get_t(self)->tm)
static VALUE time_year(VALUE s) { return LONG2NUM((long)TM(s)->tm_year + 1900); }
static VALUE time_mon(VALUE s) { return INT2FIX(TM(s)->tm_mon + 1); }
static VALUE time_mday(VALUE s) { return INT2FIX(TM(s)->tm_mday); }
static VALUE time_hour(VALUE s) { return INT2FIX(TM(s)->tm_hour); }
static VALUE time_min(VALUE s) { return INT2FIX(TM(s)->tm_min); }
static VALUE time_sec(VALUE s) { return INT2FIX(TM(s)->tm_sec); }
static VALUE time_wday(VALUE s) { return INT2FIX(TM(s)->tm_wday); }
static VALUE time_yday(VALUE s) { return INT2FIX(TM(s)->tm_yday + 1); }
static VALUE time_isdst(VALUE s) { tdata *t = get_t(s); if (t->mode) return Qfalse; return RB_BOOL(TM(s)->tm_isdst > 0); }
static VALUE time_usec(VALUE s) { return LONG2NUM(get_t(s)->nsec / 1000); }
static VALUE time_nsec(VALUE s) { return LONG2NUM(get_t(s)->nsec); }
static VALUE time_subsec(VALUE s) {
    long ns = get_t(s)->nsec;
    if (!ns) return INT2FIX(0);
    return rb_rational_new(LONG2NUM(ns), LONG2NUM(1000000000L));
}
static VALUE time_to_i(VALUE s) { return LONG2NUM((long)get_t(s)->sec); }
static VALUE time_to_f(VALUE s) { tdata *t = get_t(s); return rb_float_new((double)t->sec + (double)t->nsec / 1e9); }
static VALUE time_to_r(VALUE s) {
    tdata *t = get_t(s);
    VALUE n = rb_funcall(rb_funcall(LONG2NUM((long)t->sec), rb_intern("*"), 1, LONG2NUM(1000000000L)), rb_intern("+"), 1, LONG2NUM(t->nsec));
    return rb_rational_new(n, LONG2NUM(1000000000L));
}
VALUE rb_time_utc_offset(VALUE time) {
    tdata *t = get_t(time);
    if (t->mode == 1) return INT2FIX(0);
    calc_tm(t);
    return LONG2NUM(t->off);
}
static VALUE time_utc_offset(VALUE s) { return rb_time_utc_offset(s); }
static VALUE time_utc_p(VALUE s) { return RB_BOOL(get_t(s)->mode == 1); }
static VALUE time_zone(VALUE s) {
    tdata *t = get_t(s);
    calc_tm(t);
    if (t->mode == 2 || !t->zone[0]) return Qnil;
    return rb_usascii_str_new_cstr(t->zone);
}
static VALUE time_to_a(VALUE s) {
    rb13_tm_t *tm = TM(s);
    VALUE a[10] = {INT2FIX(tm->tm_sec), INT2FIX(tm->tm_min), INT2FIX(tm->tm_hour), INT2FIX(tm->tm_mday),
                   INT2FIX(tm->tm_mon + 1), LONG2NUM((long)tm->tm_year + 1900), INT2FIX(tm->tm_wday),
                   INT2FIX(tm->tm_yday + 1), time_isdst(s), time_zone(s)};
    return rb_ary_new_from_values(10, a);
}
#define WDAYP(name, n) static VALUE time_##name(VALUE s) { return RB_BOOL(TM(s)->tm_wday == n); }
WDAYP(sunday, 0)
WDAYP(monday, 1)
WDAYP(tuesday, 2)
WDAYP(wednesday, 3)
WDAYP(thursday, 4)
WDAYP(friday, 5)
WDAYP(saturday, 6)

/* ------------------------------------------------------------------ conversão de zona */
static VALUE time_localtime(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 0, 1);
    tdata *t = get_t(self);
    rb_check_frozen(self);
    if (argc && !NIL_P(argv[0])) {
        if (utc_name(argv[0])) { t->mode = 1; t->off = 0; }
        else { t->mode = 2; t->off = off_arg(argv[0]); }
    } else t->mode = 0;
    t->tm_ok = 0;
    return self;
}
static VALUE time_gmtime(VALUE self) {
    tdata *t = get_t(self);
    if (t->mode != 1) {
        rb_check_frozen(self);
        t->mode = 1;
        t->off = 0;
        t->tm_ok = 0;
    }
    return self;
}
static VALUE time_getlocal(int argc, const VALUE *argv, VALUE self) {
    tdata *t = get_t(self);
    VALUE n = time_make(rb_obj_class(self), t->sec, t->nsec, 0, 0);
    return time_localtime(argc, argv, n);
}
static VALUE time_getutc(VALUE self) {
    tdata *t = get_t(self);
    return time_make(rb_obj_class(self), t->sec, t->nsec, 1, 0);
}
static VALUE time_init_copy(VALUE self, VALUE orig) {
    if (self == orig) return self;
    tdata *a = get_t(self), *b = get_t(orig);
    *a = *b;
    return self;
}

/* ------------------------------------------------------------------ aritmética e comparação */
static VALUE time_plus(VALUE self, VALUE o) {
    if (is_time(o)) rb_raise(rb_eTypeError, "time + time?");
    tdata *t = get_t(self);
    long long s;
    long ns;
    num_split(o, &s, &ns);
    return time_dup_mode(self, t->sec + s, t->nsec + ns);
}
static VALUE time_minus(VALUE self, VALUE o) {
    tdata *t = get_t(self);
    if (is_time(o)) {
        tdata *u = get_t(o);
        return rb_float_new((double)(t->sec - u->sec) + (double)(t->nsec - u->nsec) / 1e9);
    }
    long long s;
    long ns;
    num_split(o, &s, &ns);
    return time_dup_mode(self, t->sec - s, t->nsec - ns);
}
VALUE rb_time_succ(VALUE time) {
    rb_warn("Time#succ is obsolete; use time + 1");
    tdata *t = get_t(time);
    return time_dup_mode(time, t->sec + 1, t->nsec);
}
static int tcmp(tdata *a, tdata *b) {
    if (a->sec != b->sec) return a->sec < b->sec ? -1 : 1;
    if (a->nsec != b->nsec) return a->nsec < b->nsec ? -1 : 1;
    return 0;
}
static VALUE time_cmp(VALUE self, VALUE o) {
    if (is_time(o)) return INT2FIX(tcmp(get_t(self), get_t(o)));
    VALUE r = rb_check_funcall(o, rb_intern("<=>"), 1, &self);
    if (r == Qundef || NIL_P(r)) return Qnil;
    return INT2FIX(-rb_cmpint(r, o, self));
}
static VALUE time_eql(VALUE self, VALUE o) { return RB_BOOL(is_time(o) && tcmp(get_t(self), get_t(o)) == 0); }
static VALUE time_hash(VALUE self) {
    tdata *t = get_t(self);
    unsigned long long h = (unsigned long long)t->sec * 0x9E3779B97F4A7C15ULL ^ (unsigned long long)t->nsec;
    return LONG2FIX((long)(h >> 2));
}
static long pow10i(int n) { long r = 1; while (n-- > 0) r *= 10; return r; }
static VALUE time_round_impl(int argc, const VALUE *argv, VALUE self, int how) {
    rb13_check_arity(argc, 0, 1);
    int nd = argc ? NUM2INT(argv[0]) : 0;
    if (nd < 0) rb_raise(rb_eArgError, "negative ndigits given");
    tdata *t = get_t(self);
    if (nd >= 9) return time_dup_mode(self, t->sec, t->nsec);
    long unit = pow10i(9 - nd);
    long r = t->nsec % unit;
    long ns = t->nsec - r;
    if (how == 0 && r * 2 >= unit) ns += unit;      /* round: metade para cima */
    else if (how == 2 && r) ns += unit;             /* ceil */
    return time_dup_mode(self, t->sec, ns);
}
static VALUE time_round(int argc, const VALUE *argv, VALUE self) { return time_round_impl(argc, argv, self, 0); }
static VALUE time_floor(int argc, const VALUE *argv, VALUE self) { return time_round_impl(argc, argv, self, 1); }
static VALUE time_ceil(int argc, const VALUE *argv, VALUE self) { return time_round_impl(argc, argv, self, 2); }

/* ------------------------------------------------------------------ strftime */
static const char *wday_full[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
static const char *mon_full[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
typedef struct { char *p; long len, cap; } sbuf;
static void sb_put(sbuf *b, const char *s, long n) {
    if (b->len + n + 1 > b->cap) {
        long nc = (b->cap + n) * 2 + 32;
        b->p = ruby_xrealloc(b->p, nc);
        b->cap = nc;
    }
    memcpy(b->p + b->len, s, n);
    b->len += n;
}
/* texto com largura, preenchimento e caixa */
static void put_text(sbuf *b, const char *s, int width, char pad, int upper, int swap) {
    long n = (long)strlen(s);
    char tmp[64];
    if (n > 63) n = 63;
    memcpy(tmp, s, n);
    tmp[n] = 0;
    for (long i = 0; i < n; i++) {
        if (upper && tmp[i] >= 'a' && tmp[i] <= 'z') tmp[i] -= 32;
        else if (swap) {
            if (tmp[i] >= 'a' && tmp[i] <= 'z') tmp[i] -= 32;
            else if (tmp[i] >= 'A' && tmp[i] <= 'Z') tmp[i] += 32;
        }
    }
    for (long i = n; i < width; i++) sb_put(b, pad == '0' ? "0" : " ", 1);
    sb_put(b, tmp, n);
}
static void put_num(sbuf *b, long long v, int defw, char defpad, int width, char pad) {
    char tmp[32];
    int neg = v < 0;
    unsigned long long u = neg ? (unsigned long long)(-v) : (unsigned long long)v;
    int n = 0;
    do { tmp[n++] = (char)('0' + u % 10); u /= 10; } while (u);
    int w = width >= 0 ? width : defw;
    char pc = pad ? pad : defpad;
    int total = n + neg;
    char out[64];
    int o = 0;
    if (pc == '-') w = 0;
    if (pc == '0' && neg) out[o++] = '-';
    for (int i = total; i < w && o < 40; i++) out[o++] = pc == '0' ? '0' : ' ';
    if (pc != '0' && neg) out[o++] = '-';
    while (n) out[o++] = tmp[--n];
    sb_put(b, out, o);
}
static int iso_week(const rb13_tm_t *tm, long *iso_year) {
    int wday = (tm->tm_wday + 6) % 7;   /* segunda = 0 */
    int yday = tm->tm_yday;
    long y = tm->tm_year + 1900L;
    int wk = (yday - wday + 10) / 7;
    if (wk < 1) {
        long py = y - 1;
        int pdays = ((py % 4 == 0 && py % 100 != 0) || py % 400 == 0) ? 366 : 365;
        wk = (yday + pdays - wday + 10) / 7;
        y = py;
    } else {
        int days = ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0) ? 366 : 365;
        if (yday - wday + 3 >= days) { wk = 1; y++; }
    }
    if (iso_year) *iso_year = y;
    return wk;
}
static void put_offset(sbuf *b, long off, int colons, int width, char pad) {
    char s[24];
    long a = off < 0 ? -off : off;
    char sign = off < 0 ? '-' : '+';
    int h = (int)(a / 3600), m = (int)(a / 60 % 60), sec = (int)(a % 60);
    int n;
    if (colons == 0) n = snprintf(s, sizeof s, "%c%02d%02d", sign, h, m);
    else if (colons == 1) n = snprintf(s, sizeof s, "%c%02d:%02d", sign, h, m);
    else if (colons == 2) n = snprintf(s, sizeof s, "%c%02d:%02d:%02d", sign, h, m, sec);
    else {
        if (sec) n = snprintf(s, sizeof s, "%c%02d:%02d:%02d", sign, h, m, sec);
        else if (m) n = snprintf(s, sizeof s, "%c%02d:%02d", sign, h, m);
        else n = snprintf(s, sizeof s, "%c%02d", sign, h);
    }
    if (width > n) {
        /* a largura vai entre o sinal e os dígitos, com zeros, como no ruby */
        sb_put(b, s, 1);
        for (int i = n; i < width; i++) sb_put(b, pad == ' ' ? " " : "0", 1);
        sb_put(b, s + 1, n - 1);
    } else sb_put(b, s, n);
}
static void fmt_time(sbuf *b, const char *f, long flen, tdata *t);
static void fmt_sub(sbuf *b, const char *f, tdata *t, int width, char pad, int upper) {
    if (width < 0 && !upper && !pad) { fmt_time(b, f, (long)strlen(f), t); return; }
    sbuf tmp = {0, 0, 0};
    fmt_time(&tmp, f, (long)strlen(f), t);
    sb_put(&tmp, "", 0);
    char z[128];
    long n = tmp.len < 127 ? tmp.len : 127;
    memcpy(z, tmp.p ? tmp.p : "", n);
    z[n] = 0;
    ruby_xfree(tmp.p);
    put_text(b, z, width, pad, upper, 0);
}
static void fmt_time(sbuf *b, const char *f, long flen, tdata *t) {
    calc_tm(t);
    const rb13_tm_t *tm = &t->tm;
    for (long i = 0; i < flen; i++) {
        if (f[i] != '%' || i + 1 >= flen) { sb_put(b, f + i, 1); continue; }
        long start = i;
        i++;
        char pad = 0;
        int upper = 0, swap = 0, colons = 0, width = -1;
        for (;; i++) {
            if (i >= flen) break;
            char c = f[i];
            if (c == '-') pad = '-';
            else if (c == '_') pad = ' ';
            else if (c == '0') pad = '0';
            else if (c == '^') upper = 1;
            else if (c == '#') swap = 1;
            else break;
        }
        while (i < flen && f[i] >= '1' && f[i] <= '9' && width < 0) {
            width = 0;
            while (i < flen && f[i] >= '0' && f[i] <= '9') width = width * 10 + (f[i++] - '0');
        }
        if (i < flen && (f[i] == 'E' || f[i] == 'O')) i++;
        while (i < flen && f[i] == ':') { colons++; i++; }
        if (i >= flen) { sb_put(b, f + start, flen - start); break; }
        char c = f[i];
        long hour12 = tm->tm_hour % 12 == 0 ? 12 : tm->tm_hour % 12;
        long year = tm->tm_year + 1900L;
        switch (c) {
        case 'Y':
            if (year < 0) put_num(b, year, 5, '0', width, pad);
            else put_num(b, year, width >= 0 ? width : 4, '0', width, pad);
            break;
        case 'C': put_num(b, year >= 0 ? year / 100 : -((99 - year) / 100), 2, '0', width, pad); break;
        case 'y': put_num(b, ((year % 100) + 100) % 100, 2, '0', width, pad); break;
        case 'm': put_num(b, tm->tm_mon + 1, 2, '0', width, pad); break;
        case 'B': put_text(b, mon_full[tm->tm_mon], width, pad, upper || swap, 0); break;
        case 'b': case 'h': {
            char s[4];
            memcpy(s, mon_full[tm->tm_mon], 3);
            s[3] = 0;
            put_text(b, s, width, pad, upper || swap, 0);
            break;
        }
        case 'd': put_num(b, tm->tm_mday, 2, '0', width, pad); break;
        case 'e': put_num(b, tm->tm_mday, 2, ' ', width, pad); break;
        case 'j': put_num(b, tm->tm_yday + 1, 3, '0', width, pad); break;
        case 'H': put_num(b, tm->tm_hour, 2, '0', width, pad); break;
        case 'k': put_num(b, tm->tm_hour, 2, ' ', width, pad); break;
        case 'I': put_num(b, hour12, 2, '0', width, pad); break;
        case 'l': put_num(b, hour12, 2, ' ', width, pad); break;
        case 'P': put_text(b, tm->tm_hour < 12 ? "am" : "pm", width, pad, upper, 0); break;
        case 'p': put_text(b, tm->tm_hour < 12 ? (swap ? "am" : "AM") : (swap ? "pm" : "PM"), width, pad, 0, 0); break;
        case 'M': put_num(b, tm->tm_min, 2, '0', width, pad); break;
        case 'S': put_num(b, tm->tm_sec, 2, '0', width, pad); break;
        case 'L': case 'N': {
            int digits = width > 0 ? width : (c == 'L' ? 3 : 9);
            char s[64];
            long ns = t->nsec;
            char d9[10];
            snprintf(d9, sizeof d9, "%09ld", ns);
            int k;
            for (k = 0; k < digits && k < 60; k++) s[k] = k < 9 ? d9[k] : '0';
            sb_put(b, s, k);
            break;
        }
        case 'z': {
            long off = t->mode == 1 ? 0 : t->off;
            put_offset(b, off, colons, width, pad);
            break;
        }
        case 'Z': {
            const char *z = t->mode == 2 ? "" : t->zone;
            put_text(b, z, width, pad, upper, swap);
            break;
        }
        case 'A': put_text(b, wday_full[tm->tm_wday], width, pad, upper || swap, 0); break;
        case 'a': {
            char s[4];
            memcpy(s, wday_full[tm->tm_wday], 3);
            s[3] = 0;
            put_text(b, s, width, pad, upper || swap, 0);
            break;
        }
        case 'u': put_num(b, tm->tm_wday == 0 ? 7 : tm->tm_wday, 1, '0', width, pad); break;
        case 'w': put_num(b, tm->tm_wday, 1, '0', width, pad); break;
        case 'G': { long iy; iso_week(tm, &iy); put_num(b, iy, 4, '0', width, pad); break; }
        case 'g': { long iy; iso_week(tm, &iy); put_num(b, ((iy % 100) + 100) % 100, 2, '0', width, pad); break; }
        case 'V': put_num(b, iso_week(tm, NULL), 2, '0', width, pad); break;
        case 'U': put_num(b, (tm->tm_yday + 7 - tm->tm_wday) / 7, 2, '0', width, pad); break;
        case 'W': put_num(b, (tm->tm_yday + 7 - (tm->tm_wday + 6) % 7) / 7, 2, '0', width, pad); break;
        case 's': put_num(b, t->sec, 1, '0', width, pad); break;
        case 'n': sb_put(b, "\n", 1); break;
        case 't': sb_put(b, "\t", 1); break;
        case '%': sb_put(b, "%", 1); break;
        case 'c': fmt_sub(b, "%a %b %e %H:%M:%S %Y", t, width, pad, upper); break;
        case 'D': case 'x': fmt_sub(b, "%m/%d/%y", t, width, pad, upper); break;
        case 'F': fmt_sub(b, "%Y-%m-%d", t, width, pad, upper); break;
        case 'T': case 'X': fmt_sub(b, "%H:%M:%S", t, width, pad, upper); break;
        case 'R': fmt_sub(b, "%H:%M", t, width, pad, upper); break;
        case 'r': fmt_sub(b, "%I:%M:%S %p", t, width, pad, upper); break;
        case 'v': fmt_sub(b, "%e-%^b-%4Y", t, width, pad, upper); break;
        case '+': fmt_sub(b, "%a %b %e %H:%M:%S %Z %Y", t, width, pad, upper); break;
        default: sb_put(b, f + start, i - start + 1); break;
        }
    }
}
static VALUE time_strftime(VALUE self, VALUE fmt) {
    fmt = rb_string_value(&fmt);
    sbuf b = {0, 0, 0};
    fmt_time(&b, RSTRING_PTR(fmt), RSTRING_LEN(fmt), get_t(self));
    VALUE r = rb_str_new(b.p ? b.p : "", b.len);
    ruby_xfree(b.p);
    rb_enc_copy(r, fmt);
    return r;
}
static VALUE strf(VALUE self, const char *f) {
    sbuf b = {0, 0, 0};
    fmt_time(&b, f, (long)strlen(f), get_t(self));
    VALUE r = rb_usascii_str_new(b.p ? b.p : "", b.len);
    ruby_xfree(b.p);
    return r;
}
static VALUE time_to_s(VALUE self) {
    return strf(self, get_t(self)->mode == 1 ? "%Y-%m-%d %H:%M:%S UTC" : "%Y-%m-%d %H:%M:%S %z");
}
static VALUE time_inspect(VALUE self) {
    tdata *t = get_t(self);
    VALUE s = strf(self, "%Y-%m-%d %H:%M:%S");
    if (t->nsec) {
        char d[16];
        snprintf(d, sizeof d, "%09ld", t->nsec);
        int n = 9;
        while (n > 0 && d[n - 1] == '0') n--;
        rb_str_cat_cstr(s, ".");
        rb_str_cat(s, d, n);
    }
    rb_str_append(s, strf(self, t->mode == 1 ? " UTC" : " %z"));
    return s;
}
static VALUE time_ctime(VALUE self) { return strf(self, "%a %b %e %H:%M:%S %Y"); }

/* formatos do time.rb */
static VALUE time_xmlschema(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 0, 1);
    int fd = argc ? NUM2INT(argv[0]) : 0;
    tdata *t = get_t(self);
    VALUE s = strf(self, "%Y-%m-%dT%H:%M:%S");
    if (fd > 0) {
        char d[16];
        snprintf(d, sizeof d, "%09ld", t->nsec);
        rb_str_cat_cstr(s, ".");
        for (int i = 0; i < fd; i++) rb_str_cat(s, i < 9 ? d + i : "0", 1);
    }
    rb_str_append(s, t->mode == 1 ? rb_usascii_str_new_cstr("Z") : strf(self, "%:z"));
    return s;
}
static VALUE time_httpdate(VALUE self) {
    tdata *t = get_t(self);
    VALUE u = time_make(rb_cTime, t->sec, t->nsec, 1, 0);
    return strf(u, "%a, %d %b %Y %H:%M:%S GMT");
}
static VALUE time_rfc2822(VALUE self) {
    tdata *t = get_t(self);
    return strf(self, t->mode == 1 ? "%a, %d %b %Y %H:%M:%S -0000" : "%a, %d %b %Y %H:%M:%S %z");
}

/* ------------------------------------------------------------------ parsers */
static int rdnum(const char **pp, const char *e, int maxd, long *out) {
    const char *p = *pp;
    long v = 0;
    int n = 0;
    while (p < e && n < maxd && *p >= '0' && *p <= '9') { v = v * 10 + (*p - '0'); p++; n++; }
    if (!n) return 0;
    *pp = p;
    *out = v;
    return n;
}
static int mon_from(const char *p, const char *e) {
    static const char *m = "janfebmaraprmayjunjulaugsepoctnovdec";
    if (e - p < 3) return 0;
    for (int i = 0; i < 12; i++)
        if ((p[0] | 0x20) == m[i * 3] && (p[1] | 0x20) == m[i * 3 + 1] && (p[2] | 0x20) == m[i * 3 + 2]) return i + 1;
    return 0;
}
static void skip_sp(const char **p, const char *e) { while (*p < e && (**p == ' ' || **p == '\t')) (*p)++; }
typedef struct { civil c; int has_zone, utc; long off; int has_time; } parsed;
static int parse_zone(const char **pp, const char *e, parsed *r) {
    const char *p = *pp;
    skip_sp(&p, e);
    if (p >= e) return 1;
    if (*p == 'Z' && (p + 1 == e || p[1] == ' ')) { r->has_zone = r->utc = 1; *pp = p + 1; return 1; }
    if (e - p >= 3 && (!memcmp(p, "UTC", 3) || !memcmp(p, "GMT", 3))) {
        p += 3;
        r->has_zone = 1;
        r->utc = 1;
        if (p < e && (*p == '+' || *p == '-')) { r->utc = 0; goto num; }
        *pp = p;
        return 1;
    }
    if (*p == '+' || *p == '-') {
num:;
        const char *q = p;
        char buf[12];
        int n = 0;
        while (q < e && n < 9 && (q == p || (*q >= '0' && *q <= '9') || *q == ':')) buf[n++] = *q++;
        buf[n] = 0;
        long off;
        if (!parse_off_str(buf, n, &off)) return 0;
        r->has_zone = 1;
        r->utc = 0;
        r->off = off;
        *pp = q;
        return 1;
    }
    /* abreviações norte-americanas do RFC 2822 */
    static const struct { const char *n; int h; } z[] = {{"EST", -5}, {"EDT", -4}, {"CST", -6}, {"CDT", -5}, {"MST", -7}, {"MDT", -6}, {"PST", -8}, {"PDT", -7}, {"UT", 0}, {NULL, 0}};
    for (int i = 0; z[i].n; i++) {
        size_t l = strlen(z[i].n);
        if ((size_t)(e - p) >= l && !memcmp(p, z[i].n, l)) {
            r->has_zone = 1;
            r->utc = z[i].h == 0;
            r->off = z[i].h * 3600L;
            *pp = p + l;
            return 1;
        }
    }
    return 1;
}
static int parse_hms(const char **pp, const char *e, parsed *r) {
    const char *p = *pp;
    long h, m, s = 0;
    if (!rdnum(&p, e, 2, &h) || p >= e || *p != ':') return 0;
    p++;
    if (!rdnum(&p, e, 2, &m)) return 0;
    if (p < e && *p == ':') {
        p++;
        if (!rdnum(&p, e, 2, &s)) return 0;
        if (p < e && (*p == '.' || *p == ',')) {
            p++;
            long ns = 0;
            int d = 0;
            while (p < e && *p >= '0' && *p <= '9') { if (d < 9) { ns = ns * 10 + (*p - '0'); d++; } p++; }
            while (d++ < 9) ns *= 10;
            r->c.nsec = ns;
        }
    }
    r->c.hour = (int)h;
    r->c.min = (int)m;
    r->c.sec = (int)s;
    r->has_time = 1;
    *pp = p;
    return 1;
}
/* AAAA-MM-DD[(T| )HH:MM[:SS[.fff]]][zona] ou AAAA/MM/DD, DD Mon AAAA, Dia, DD Mon AAAA HH:MM:SS zona, HH:MM[:SS] */
static int parse_any(const char *p, const char *e, parsed *r, int strict_iso) {
    memset(r, 0, sizeof *r);
    r->c.mon = 1;
    r->c.mday = 1;
    skip_sp(&p, e);
    /* nome do dia da semana opcional */
    if (e - p >= 3 && ((p[0] | 0x20) >= 'a' && (p[0] | 0x20) <= 'z') && !mon_from(p, e)) {
        while (p < e && ((*p | 0x20) >= 'a' && (*p | 0x20) <= 'z')) p++;
        if (p < e && *p == ',') p++;
        skip_sp(&p, e);
    }
    const char *save = p;
    long a, b2, c;
    int na = rdnum(&p, e, 9, &a);
    if (na >= 3 && p < e && (*p == '-' || *p == '/')) {
        char sep = *p++;
        if (!rdnum(&p, e, 2, &b2) || p >= e || *p != sep) return 0;
        p++;
        if (!rdnum(&p, e, 2, &c)) return 0;
        r->c.year = a;
        r->c.mon = (int)b2;
        r->c.mday = (int)c;
        if (p < e && (*p == 'T' || *p == 't' || *p == ' ')) {
            const char *q = p + 1;
            skip_sp(&q, e);
            if (parse_hms(&q, e, r)) p = q;
            else if (strict_iso && (*p == 'T' || *p == 't')) return 0;
        } else if (strict_iso && p < e) return 0;
    } else if (na >= 1 && na <= 2 && p < e && (*p == ' ' || *p == '-') && mon_from(p + 1, e)) {
        r->c.mday = (int)a;
        r->c.mon = mon_from(p + 1, e);
        p += 4;
        while (p < e && ((*p | 0x20) >= 'a' && (*p | 0x20) <= 'z')) p++;
        if (p < e && (*p == ' ' || *p == '-')) p++;
        if (!rdnum(&p, e, 9, &c)) return 0;
        r->c.year = c < 50 && p - save < 9 ? c + 2000 : c < 100 ? c + 1900 : c;
        skip_sp(&p, e);
        const char *q = p;
        if (parse_hms(&q, e, r)) p = q;
    } else if (na >= 1 && na <= 2 && p < e && *p == ':') {
        p = save;
        if (!parse_hms(&p, e, r)) return 0;
        r->c.year = -1;   /* só a hora: o chamador completa com a data de hoje */
    } else if (!na && mon_from(p, e)) {
        r->c.mon = mon_from(p, e);
        while (p < e && ((*p | 0x20) >= 'a' && (*p | 0x20) <= 'z')) p++;
        skip_sp(&p, e);
        if (!rdnum(&p, e, 2, &b2)) return 0;
        r->c.mday = (int)b2;
        skip_sp(&p, e);
        const char *q = p;
        if (parse_hms(&q, e, r)) { p = q; skip_sp(&p, e); }
        if (!rdnum(&p, e, 9, &c)) return 0;
        r->c.year = c;
    } else return 0;
    if (!parse_zone(&p, e, r)) return 0;
    skip_sp(&p, e);
    if (strict_iso && p != e) return 0;
    return 1;
}
static VALUE build_parsed(VALUE klass, parsed *r) {
    if (r->c.year == -1) {
        long now = 0;
        struct rb13_timespec ts;
        rb_timespec_now(&ts);
        now = ts.tv_sec;
        rb13_tm_t lt;
        localtime_r(&now, &lt);
        r->c.year = lt.tm_year + 1900L;
        r->c.mon = lt.tm_mon + 1;
        r->c.mday = lt.tm_mday;
    }
    if (r->c.mon < 1 || r->c.mon > 12 || r->c.mday < 1 || r->c.mday > 31 || r->c.hour > 24 || r->c.min > 59 || r->c.sec > 60)
        rb_raise(rb_eArgError, "argument out of range");
    if (r->has_zone) {
        long long s = civil_utc_secs(&r->c) - (r->utc ? 0 : r->off);
        return time_make(klass, s, r->c.nsec, r->utc ? 1 : 2, r->utc ? 0 : r->off);
    }
    return time_local_civil(klass, &r->c);
}
static VALUE time_s_parse(int argc, const VALUE *argv, VALUE klass) {
    rb13_check_arity(argc, 1, 2);
    VALUE s = rb_string_value((VALUE *)&argv[0]);
    parsed r;
    if (!parse_any(RSTRING_PTR(s), RSTRING_PTR(s) + RSTRING_LEN(s), &r, 0))
        rb_raise(rb_eArgError, "no time information in %s", RSTRING_PTR(rb_inspect(s)));
    return build_parsed(klass, &r);
}
static VALUE time_s_xmlschema(int argc, const VALUE *argv, VALUE klass) {
    rb13_check_arity(argc, 1, 2);
    VALUE s = rb_string_value((VALUE *)&argv[0]);
    parsed r;
    if (!parse_any(RSTRING_PTR(s), RSTRING_PTR(s) + RSTRING_LEN(s), &r, 1) || r.c.year == -1)
        rb_raise(rb_eArgError, "invalid xmlschema format: %s", RSTRING_PTR(rb_inspect(s)));
    return build_parsed(klass, &r);
}
static VALUE time_s_rfc2822(int argc, const VALUE *argv, VALUE klass) {
    rb13_check_arity(argc, 1, 2);
    VALUE s = rb_string_value((VALUE *)&argv[0]);
    parsed r;
    if (!parse_any(RSTRING_PTR(s), RSTRING_PTR(s) + RSTRING_LEN(s), &r, 0) || !r.has_time || r.c.year == -1)
        rb_raise(rb_eArgError, "not RFC 2822 compliant date: %s", RSTRING_PTR(rb_inspect(s)));
    return build_parsed(klass, &r);
}
static VALUE time_s_httpdate(int argc, const VALUE *argv, VALUE klass) {
    rb13_check_arity(argc, 1, 2);
    VALUE s = rb_string_value((VALUE *)&argv[0]);
    parsed r;
    if (!parse_any(RSTRING_PTR(s), RSTRING_PTR(s) + RSTRING_LEN(s), &r, 0) || !r.has_time || r.c.year == -1)
        rb_raise(rb_eArgError, "not RFC 2616 compliant date: %s", RSTRING_PTR(rb_inspect(s)));
    r.has_zone = 1;
    r.utc = 1;
    r.off = 0;
    return build_parsed(klass, &r);
}

/* ------------------------------------------------------------------ intervalos para a API C */
static void to_interval(VALUE num, int interval, long long *sec, long *nsec) {
    if (is_time(num)) {
        if (interval) rb_raise(rb_eTypeError, "can't convert Time into time interval");
        tdata *t = get_t(num);
        *sec = t->sec;
        *nsec = t->nsec;
        return;
    }
    if (NIL_P(num) || STRING_P(num) || num == Qtrue || num == Qfalse)
        rb_raise(rb_eTypeError, "can't convert %s into time interval", NIL_P(num) ? "nil" : rb_obj_classname(num));
    num_split(num, sec, nsec);
    if (interval && (*sec < 0)) rb_raise(rb_eArgError, "time interval must not be negative");
}
struct rb13_timeval rb_time_interval(VALUE num) {
    long long s;
    long ns;
    to_interval(num, 1, &s, &ns);
    struct rb13_timeval tv = {(long)s, (int)(ns / 1000)};
    return tv;
}
struct rb13_timeval rb_time_timeval(VALUE time) {
    long long s;
    long ns;
    to_interval(time, 0, &s, &ns);
    struct rb13_timeval tv = {(long)s, (int)(ns / 1000)};
    return tv;
}
struct rb13_timespec rb_time_timespec(VALUE time) {
    long long s;
    long ns;
    to_interval(time, 0, &s, &ns);
    struct rb13_timespec ts = {(long)s, ns};
    return ts;
}

void rb13_init_time_proc(void) {
    rb_cTime = rb_define_class("Time", rb_cObject);
    rb_include_module(rb_cTime, rb_mComparable);
    rb_define_alloc_func(rb_cTime, time_alloc);
    rb_define_singleton_method(rb_cTime, "now", (VALUE(*)())time_s_now, -1);
    rb_define_singleton_method(rb_cTime, "at", (VALUE(*)())time_s_at, -1);
    rb_define_singleton_method(rb_cTime, "utc", (VALUE(*)())time_s_utc, -1);
    rb_define_singleton_method(rb_cTime, "gm", (VALUE(*)())time_s_utc, -1);
    rb_define_singleton_method(rb_cTime, "local", (VALUE(*)())time_s_local, -1);
    rb_define_singleton_method(rb_cTime, "mktime", (VALUE(*)())time_s_local, -1);
    rb_define_singleton_method(rb_cTime, "parse", (VALUE(*)())time_s_parse, -1);
    rb_define_singleton_method(rb_cTime, "iso8601", (VALUE(*)())time_s_xmlschema, -1);
    rb_define_singleton_method(rb_cTime, "xmlschema", (VALUE(*)())time_s_xmlschema, -1);
    rb_define_singleton_method(rb_cTime, "rfc2822", (VALUE(*)())time_s_rfc2822, -1);
    rb_define_singleton_method(rb_cTime, "rfc822", (VALUE(*)())time_s_rfc2822, -1);
    rb_define_singleton_method(rb_cTime, "httpdate", (VALUE(*)())time_s_httpdate, -1);
    rb_define_method(rb_cTime, "initialize", (VALUE(*)())time_initialize, -1);
    rb_define_method(rb_cTime, "initialize_copy", (VALUE(*)())time_init_copy, 1);
    rb_define_method(rb_cTime, "year", (VALUE(*)())time_year, 0);
    rb_define_method(rb_cTime, "mon", (VALUE(*)())time_mon, 0);
    rb_define_method(rb_cTime, "month", (VALUE(*)())time_mon, 0);
    rb_define_method(rb_cTime, "day", (VALUE(*)())time_mday, 0);
    rb_define_method(rb_cTime, "mday", (VALUE(*)())time_mday, 0);
    rb_define_method(rb_cTime, "hour", (VALUE(*)())time_hour, 0);
    rb_define_method(rb_cTime, "min", (VALUE(*)())time_min, 0);
    rb_define_method(rb_cTime, "sec", (VALUE(*)())time_sec, 0);
    rb_define_method(rb_cTime, "wday", (VALUE(*)())time_wday, 0);
    rb_define_method(rb_cTime, "yday", (VALUE(*)())time_yday, 0);
    rb_define_method(rb_cTime, "isdst", (VALUE(*)())time_isdst, 0);
    rb_define_method(rb_cTime, "dst?", (VALUE(*)())time_isdst, 0);
    rb_define_method(rb_cTime, "usec", (VALUE(*)())time_usec, 0);
    rb_define_method(rb_cTime, "tv_usec", (VALUE(*)())time_usec, 0);
    rb_define_method(rb_cTime, "nsec", (VALUE(*)())time_nsec, 0);
    rb_define_method(rb_cTime, "tv_nsec", (VALUE(*)())time_nsec, 0);
    rb_define_method(rb_cTime, "subsec", (VALUE(*)())time_subsec, 0);
    rb_define_method(rb_cTime, "to_i", (VALUE(*)())time_to_i, 0);
    rb_define_method(rb_cTime, "tv_sec", (VALUE(*)())time_to_i, 0);
    rb_define_method(rb_cTime, "to_f", (VALUE(*)())time_to_f, 0);
    rb_define_method(rb_cTime, "to_r", (VALUE(*)())time_to_r, 0);
    rb_define_method(rb_cTime, "to_a", (VALUE(*)())time_to_a, 0);
    rb_define_method(rb_cTime, "utc_offset", (VALUE(*)())time_utc_offset, 0);
    rb_define_method(rb_cTime, "gmt_offset", (VALUE(*)())time_utc_offset, 0);
    rb_define_method(rb_cTime, "gmtoff", (VALUE(*)())time_utc_offset, 0);
    rb_define_method(rb_cTime, "utc?", (VALUE(*)())time_utc_p, 0);
    rb_define_method(rb_cTime, "gmt?", (VALUE(*)())time_utc_p, 0);
    rb_define_method(rb_cTime, "zone", (VALUE(*)())time_zone, 0);
    rb_define_method(rb_cTime, "sunday?", (VALUE(*)())time_sunday, 0);
    rb_define_method(rb_cTime, "monday?", (VALUE(*)())time_monday, 0);
    rb_define_method(rb_cTime, "tuesday?", (VALUE(*)())time_tuesday, 0);
    rb_define_method(rb_cTime, "wednesday?", (VALUE(*)())time_wednesday, 0);
    rb_define_method(rb_cTime, "thursday?", (VALUE(*)())time_thursday, 0);
    rb_define_method(rb_cTime, "friday?", (VALUE(*)())time_friday, 0);
    rb_define_method(rb_cTime, "saturday?", (VALUE(*)())time_saturday, 0);
    rb_define_method(rb_cTime, "localtime", (VALUE(*)())time_localtime, -1);
    rb_define_method(rb_cTime, "gmtime", (VALUE(*)())time_gmtime, 0);
    rb_define_method(rb_cTime, "utc", (VALUE(*)())time_gmtime, 0);
    rb_define_method(rb_cTime, "getlocal", (VALUE(*)())time_getlocal, -1);
    rb_define_method(rb_cTime, "getutc", (VALUE(*)())time_getutc, 0);
    rb_define_method(rb_cTime, "getgm", (VALUE(*)())time_getutc, 0);
    rb_define_method(rb_cTime, "+", (VALUE(*)())time_plus, 1);
    rb_define_method(rb_cTime, "-", (VALUE(*)())time_minus, 1);
    rb_define_method(rb_cTime, "succ", (VALUE(*)())rb_time_succ, 0);
    rb_define_method(rb_cTime, "<=>", (VALUE(*)())time_cmp, 1);
    rb_define_method(rb_cTime, "eql?", (VALUE(*)())time_eql, 1);
    rb_define_method(rb_cTime, "hash", (VALUE(*)())time_hash, 0);
    rb_define_method(rb_cTime, "round", (VALUE(*)())time_round, -1);
    rb_define_method(rb_cTime, "floor", (VALUE(*)())time_floor, -1);
    rb_define_method(rb_cTime, "ceil", (VALUE(*)())time_ceil, -1);
    rb_define_method(rb_cTime, "strftime", (VALUE(*)())time_strftime, 1);
    rb_define_method(rb_cTime, "to_s", (VALUE(*)())time_to_s, 0);
    rb_define_method(rb_cTime, "inspect", (VALUE(*)())time_inspect, 0);
    rb_define_method(rb_cTime, "ctime", (VALUE(*)())time_ctime, 0);
    rb_define_method(rb_cTime, "asctime", (VALUE(*)())time_ctime, 0);
    rb_define_method(rb_cTime, "xmlschema", (VALUE(*)())time_xmlschema, -1);
    rb_define_method(rb_cTime, "iso8601", (VALUE(*)())time_xmlschema, -1);
    rb_define_method(rb_cTime, "httpdate", (VALUE(*)())time_httpdate, 0);
    rb_define_method(rb_cTime, "rfc2822", (VALUE(*)())time_rfc2822, 0);
    rb_define_method(rb_cTime, "rfc822", (VALUE(*)())time_rfc2822, 0);
}
