/*
 * CoreMedia (CMTime.h, CMTimeRange.h): descrições em CFString, *Show no stderr e os dicionários de CMTimeRange e
 * CMTimeMapping. O formato das descrições é o do CoreMedia: "{3/600 = 0.005}", "{INVALID}", "{+INFINITY}",
 * "{1/10 = 0.100, rounded}", "{..., epoch=3}"; faixa "{{início}, {duração}}"; mapeamento "{{origem}, {destino}}".
 */
#include "cm_objs.h"

typedef struct { cm_time_t start, duration; } cm_range_t;
typedef struct { cm_range_t source, target; } cm_mapping_t;
long write(int fd, const void *buf, size_t n);
id CMTimeCopyAsDictionary(cm_time_t t, void *alloc);
cm_time_t CMTimeMakeFromDictionary(id d);
id CMTimeRangeCopyAsDictionary(cm_range_t r, void *alloc);
extern const cm_range_t kCMTimeRangeInvalid;

enum { F_VALID = 1, F_ROUNDED = 2, F_POSINF = 4, F_NEGINF = 8, F_INDEF = 16 };

typedef struct { char *p; size_t n, cap; } sbuf_t;
static void put(sbuf_t *b, const char *s) {
    while (*s && b->n + 1 < b->cap) b->p[b->n++] = *s++;
    b->p[b->n] = 0;
}
static void put_i64(sbuf_t *b, i64 v) {
    char t[24];
    int k = 0;
    u64 u = v < 0 ? (u64)0 - (u64)v : (u64)v;
    do { t[k++] = (char)('0' + u % 10); u /= 10; } while (u);
    if (v < 0) t[k++] = '-';
    char o[25];
    for (int i = 0; i < k; i++) o[i] = t[k - 1 - i];
    o[k] = 0;
    put(b, o);
}
/* valor/escala com 3 casas, arredondado como o printf("%.3f") */
static void put_secs(sbuf_t *b, i64 value, i32 scale) {
    int neg = (value < 0) != (scale < 0) && value != 0;
    u64 v = value < 0 ? (u64)0 - (u64)value : (u64)value;
    u64 s = scale < 0 ? (u64)0 - (u64)(i64)scale : (u64)scale;
    if (!s) { put(b, "nan"); return; }
    /* parte inteira e milésimos com arredondamento de meio para cima (sem passar por double: valores de 64 bits) */
    u64 ip = v / s, rem = v % s;
    unsigned __int128 m = ((unsigned __int128)rem * 2000 + s) / (2 * s);
    if (m >= 1000) { ip++; m -= 1000; }
    if (neg) put(b, "-");
    put_i64(b, (i64)ip);
    char f[5] = {'.', (char)('0' + (int)(m / 100)), (char)('0' + (int)(m / 10 % 10)), (char)('0' + (int)(m % 10)), 0};
    put(b, f);
}
static void put_time(sbuf_t *b, cm_time_t t) {
    if (!(t.flags & F_VALID)) { put(b, "{INVALID}"); return; }
    if (t.flags & F_POSINF) { put(b, "{+INFINITY}"); return; }
    if (t.flags & F_NEGINF) { put(b, "{-INFINITY}"); return; }
    if (t.flags & F_INDEF) { put(b, "{INDEFINITE}"); return; }
    put(b, "{");
    put_i64(b, t.value);
    put(b, "/");
    put_i64(b, t.timescale);
    put(b, " = ");
    put_secs(b, t.value, t.timescale);
    if (t.flags & F_ROUNDED) put(b, ", rounded");
    if (t.epoch) { put(b, ", epoch="); put_i64(b, t.epoch); }
    put(b, "}");
}
static void put_range(sbuf_t *b, cm_range_t r) {
    put(b, "{");
    put_time(b, r.start);
    put(b, ", ");
    put_time(b, r.duration);
    put(b, "}");
}
static void put_mapping(sbuf_t *b, cm_mapping_t m) {
    put(b, "{");
    put_range(b, m.source);
    put(b, ", ");
    put_range(b, m.target);
    put(b, "}");
}
static void show(const char *s, size_t n) {
    write(2, s, n);
    write(2, "\n", 1);
}

id CMTimeCopyDescription(void *alloc, cm_time_t t) {
    (void)alloc;
    char buf[128];
    sbuf_t b = {buf, 0, sizeof buf};
    buf[0] = 0;
    put_time(&b, t);
    return objc_retain(cx_str(buf));
}
id CMTimeRangeCopyDescription(void *alloc, cm_range_t r) {
    (void)alloc;
    char buf[256];
    sbuf_t b = {buf, 0, sizeof buf};
    buf[0] = 0;
    put_range(&b, r);
    return objc_retain(cx_str(buf));
}
id CMTimeMappingCopyDescription(void *alloc, cm_mapping_t m) {
    (void)alloc;
    char buf[512];
    sbuf_t b = {buf, 0, sizeof buf};
    buf[0] = 0;
    put_mapping(&b, m);
    return objc_retain(cx_str(buf));
}
void CMTimeShow(cm_time_t t) {
    char buf[128];
    sbuf_t b = {buf, 0, sizeof buf};
    buf[0] = 0;
    put_time(&b, t);
    show(buf, b.n);
}
void CMTimeRangeShow(cm_range_t r) {
    char buf[256];
    sbuf_t b = {buf, 0, sizeof buf};
    buf[0] = 0;
    put_range(&b, r);
    show(buf, b.n);
}
void CMTimeMappingShow(cm_mapping_t m) {
    char buf[512];
    sbuf_t b = {buf, 0, sizeof buf};
    buf[0] = 0;
    put_mapping(&b, m);
    show(buf, b.n);
}

/* dicionários: faixa {start, duration}; mapeamento {source, target}, cada um uma faixa */
static id dget(id d, const char *k) { return d ? MSG(id, d, "objectForKey:", cx_str(k)) : 0; }
cm_range_t CMTimeRangeMakeFromDictionary(id d) {
    id s = dget(d, "start"), u = dget(d, "duration");
    if (!s || !u) return kCMTimeRangeInvalid;
    cm_range_t r = {CMTimeMakeFromDictionary(s), CMTimeMakeFromDictionary(u)};
    return r;
}
id CMTimeMappingCopyAsDictionary(cm_mapping_t m, void *alloc) {
    id d = MSG0(id, (id)cx_class_named("NSMutableDictionary"), "new");
    if (!d) return 0;
    id s = CMTimeRangeCopyAsDictionary(m.source, alloc), t = CMTimeRangeCopyAsDictionary(m.target, alloc);
    if (s) { MSG(void, d, "setObject:forKey:", s, cx_str("source")); objc_release(s); }
    if (t) { MSG(void, d, "setObject:forKey:", t, cx_str("target")); objc_release(t); }
    return d;
}
cm_mapping_t CMTimeMappingMakeFromDictionary(id d) {
    cm_mapping_t m = {kCMTimeRangeInvalid, kCMTimeRangeInvalid};
    id s = dget(d, "source"), t = dget(d, "target");
    if (s) m.source = CMTimeRangeMakeFromDictionary(s);
    if (t) m.target = CMTimeRangeMakeFromDictionary(t);
    return m;
}
