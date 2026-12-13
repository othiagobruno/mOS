/*
 * mOS libSystem — CFDateComponents, CFDateInterval e o que faltava do CFCalendar.
 *
 * Ponte toll-free como o resto do CF do mOS: CFDateComponentsRef é o NSDateComponents de fdn_i18n.c e
 * CFCalendarRef é o NSCalendar. As unidades (kCFCalendarUnit*) têm os mesmos valores das NSCalendarUnit e o
 * valor indefinido é kCFDateComponentUndefined (LONG_MAX), o mesmo NSDateComponentUndefined.
 *
 * CFDateInterval: o mOS não tem NSDateInterval; o objeto aqui guarda início (CFAbsoluteTime) e duração e
 * responde a -startDate/-endDate/-duration, com as regras de comparação/interseção do NSDateInterval.
 */
#include "foundation.h"
#include "libc.h"
#include "fdn_i18n_core.h"

id objc_retain(id o);
void objc_release(id o);
void cx_object_free(id o);
id CFDateCreate(void *alloc, double at);
double CFDateGetAbsoluteTime(id d);
id CFCalendarCreateWithIdentifier(void *alloc, id ident);
id CFCalendarGetIdentifier(id cal);

/* layout do NSDateComponents de fdn_i18n.c (dc_t): só o campo leap_month é lido diretamente aqui */
typedef struct { cx_class_t *isa; fdn_comps c; id cal; id tz; } cfdc_t;
static cx_class_t *cfdc_class(void) { static cx_class_t *k; if (!k) k = cx_class_named("NSDateComponents"); return k; }
static cfdc_t *cfdc_of(id o) { return o && cfdc_class() && cx_is_subclass(object_getClass(o), cfdc_class()) ? (cfdc_t *)o : 0; }

u64 CFDateComponentsGetTypeID(void) { return 0x2D4; }
id CFDateComponentsCreate(void *alloc) {
    (void)alloc;
    cx_class_t *k = cfdc_class();
    return k ? MSG0(id, MSG0(id, (id)k, "alloc"), "init") : 0;
}
id CFDateComponentsCreateCopy(void *alloc, id dc) { (void)alloc; return cfdc_of(dc) ? MSG0(id, dc, "copy") : 0; }
long CFDateComponentsGetValue(id dc, unsigned long unit) {
    return cfdc_of(dc) ? MSG(long, dc, "valueForComponent:", (u64)unit) : (long)FDN_UNDEF;
}
void CFDateComponentsSetValue(id dc, unsigned long unit, long v) {
    if (cfdc_of(dc)) MSG(void, dc, "setValue:forComponent:", (i64)v, (u64)unit);
}
id CFDateComponentsCopyCalendar(id dc) { id c = cfdc_of(dc) ? MSG0(id, dc, "calendar") : 0; return c ? objc_retain(c) : 0; }
void CFDateComponentsSetCalendar(id dc, id cal) { if (cfdc_of(dc)) MSG(void, dc, "setCalendar:", cal); }
id CFDateComponentsCopyTimeZone(id dc) { id t = cfdc_of(dc) ? MSG0(id, dc, "timeZone") : 0; return t ? objc_retain(t) : 0; }
void CFDateComponentsSetTimeZone(id dc, id tz) { if (cfdc_of(dc)) MSG(void, dc, "setTimeZone:", tz); }
u8 CFDateComponentsIsLeapMonthSet(id dc) { cfdc_t *d = cfdc_of(dc); return d && d->c.leap_month != -1; }
u8 CFDateComponentsIsLeapMonth(id dc) { cfdc_t *d = cfdc_of(dc); return d && d->c.leap_month == 1; }
/* "dia repetido" (o dia que se repete quando o fuso volta no horário de verão): o NSDateComponents do mOS
 * não tem esse campo, então ele nunca está definido */
u8 CFDateComponentsIsRepeatedDaySet(id dc) { (void)dc; return 0; }
u8 CFDateComponentsIsRepeatedDay(id dc) { (void)dc; return 0; }
u8 CFDateComponentsIsValidDate(id dc) { return cfdc_of(dc) && MSG0(BOOL, dc, "isValidDate"); }
u8 CFDateComponentsIsValidDateInCalendar(id dc, id cal) { return cfdc_of(dc) && cal && MSG(BOOL, dc, "isValidDateInCalendar:", cal); }
/* a data (no calendário dado) bate com todos os componentes definidos em dc */
u8 CFDateComponentsDateMatchesComponents(id dc, id cal, id date) {
    if (!cfdc_of(dc) || !cal || !date) return 0;
    return MSG(BOOL, cal, "date:matchesComponents:", date, dc);
}

/* ---- CFCalendar */
id CFCalendarCreateDateComponentsFromDate(void *alloc, id cal, unsigned long units, id date) {
    (void)alloc;
    id c = cal && date ? MSG(id, cal, "components:fromDate:", (u64)units, date) : 0;
    return c ? objc_retain(c) : 0;
}
id CFCalendarCreateDateFromComponents(void *alloc, id cal, id dc) {
    (void)alloc;
    id d = cal && cfdc_of(dc) ? MSG(id, cal, "dateFromComponents:", dc) : 0;
    return d ? objc_retain(d) : 0;
}
long CFCalendarGetComponentFromDate(id cal, unsigned long unit, id date) {
    return cal && date ? MSG(long, cal, "component:fromDate:", (u64)unit, date) : (long)FDN_UNDEF;
}
/* início do calendário gregoriano (15/10/1582, o corte da ICU): só faz sentido no calendário gregoriano */
id CFCalendarCopyGregorianStartDate(id cal) {
    id ident = cal ? CFCalendarGetIdentifier(cal) : 0;
    if (!ident || strcmp(cx_cstr(ident), "gregorian")) return 0;
    return CFDateCreate(0, -13197600000.0);   /* 1582-10-15 00:00 UTC em CFAbsoluteTime */
}

/* ---- CFDateInterval */
typedef struct { cx_class_t *isa; double start, dur; } cfdi_t;
static cx_class_t cfdi_c, cfdi_m;
static cfdi_t *cfdi_of(id o) { return o && cfdi_c.isa && object_getClass(o) == &cfdi_c ? (cfdi_t *)o : 0; }
id objc_autorelease(id o);
static id cfdi_start(id self, SEL s) { (void)s; return objc_autorelease(CFDateCreate(0, ((cfdi_t *)self)->start)); }
static id cfdi_end(id self, SEL s) { (void)s; cfdi_t *d = (cfdi_t *)self; return objc_autorelease(CFDateCreate(0, d->start + d->dur)); }
static double cfdi_duration(id self, SEL s) { (void)s; return ((cfdi_t *)self)->dur; }
static BOOL cfdi_equal(id self, SEL s, id o) {
    (void)s;
    cfdi_t *a = (cfdi_t *)self, *b = cfdi_of(o);
    return b && a->start == b->start && a->dur == b->dur;
}
static u64 cfdi_hash(id self, SEL s) { (void)s; cfdi_t *d = (cfdi_t *)self; return (u64)(i64)d->start ^ ((u64)(i64)d->dur << 17); }
static id cfdi_copy(id self, SEL s) { (void)s; return objc_retain(self); }   /* imutável */
static id cfdi_copy_zone(id self, SEL s, void *z) { (void)z; return cfdi_copy(self, s); }
static id cfdi_desc(id self, SEL s) {
    (void)s;
    cfdi_t *d = (cfdi_t *)self;
    char b[128];
    snprintf(b, sizeof b, "<CFDateInterval %p> start %.3f, duration %.3f", (void *)self, d->start, d->dur);
    return cx_str(b);
}
u64 CFDateIntervalGetTypeID(void) { return 0x2D5; }
static u64 cfdi_tid(id self, SEL s) { (void)self; (void)s; return 0x2D5; }
static id cfdi_new(double start, double dur) {
    if (!cfdi_c.isa) {
        cx_define_class(&cfdi_c, &cfdi_m, "__mOSCFDateInterval", cx_class_named("NSObject"), (u32)(sizeof(cfdi_t) - 8));
        cx_add_method(&cfdi_c, "startDate", (void *)cfdi_start);
        cx_add_method(&cfdi_c, "endDate", (void *)cfdi_end);
        cx_add_method(&cfdi_c, "duration", (void *)cfdi_duration);
        cx_add_method(&cfdi_c, "isEqual:", (void *)cfdi_equal);
        cx_add_method(&cfdi_c, "hash", (void *)cfdi_hash);
        cx_add_method(&cfdi_c, "copy", (void *)cfdi_copy);
        cx_add_method(&cfdi_c, "copyWithZone:", (void *)cfdi_copy_zone);
        cx_add_method(&cfdi_c, "description", (void *)cfdi_desc);
        cx_add_method(&cfdi_c, "_cfTypeID", (void *)cfdi_tid);
    }
    cfdi_t *d = (cfdi_t *)cx_alloc_instance(&cfdi_c);
    if (d) { d->start = start; d->dur = dur; }
    return (id)d;
}
/* duração negativa não é válida (o NSDateInterval lança exceção; aqui devolve NULL) */
id CFDateIntervalCreate(void *alloc, id start, double dur) {
    (void)alloc;
    if (!start || dur < 0) return 0;
    return cfdi_new(CFDateGetAbsoluteTime(start), dur);
}
id CFDateIntervalCreateWithEndDate(void *alloc, id start, id end) {
    (void)alloc;
    if (!start || !end) return 0;
    double s = CFDateGetAbsoluteTime(start), e = CFDateGetAbsoluteTime(end);
    return e < s ? 0 : cfdi_new(s, e - s);
}
double CFDateIntervalGetDuration(id di) { cfdi_t *d = cfdi_of(di); return d ? d->dur : 0; }
id CFDateIntervalCopyStartDate(id di) { cfdi_t *d = cfdi_of(di); return d ? CFDateCreate(0, d->start) : 0; }
id CFDateIntervalCopyEndDate(id di) { cfdi_t *d = cfdi_of(di); return d ? CFDateCreate(0, d->start + d->dur) : 0; }
/* ordena pelo início e, empatado, pela duração (a regra do -[NSDateInterval compare:]) */
long CFDateIntervalCompare(id a, id b) {
    cfdi_t *x = cfdi_of(a), *y = cfdi_of(b);
    if (!x || !y) return 0;
    if (x->start != y->start) return x->start < y->start ? -1 : 1;
    if (x->dur != y->dur) return x->dur < y->dur ? -1 : 1;
    return 0;
}
u8 CFDateIntervalIntersectsDateInterval(id a, id b) {
    cfdi_t *x = cfdi_of(a), *y = cfdi_of(b);
    if (!x || !y) return 0;
    return x->start <= y->start + y->dur && y->start <= x->start + x->dur;
}
id CFDateIntervalCreateIntersectionWithDateInterval(void *alloc, id a, id b) {
    (void)alloc;
    cfdi_t *x = cfdi_of(a), *y = cfdi_of(b);
    if (!x || !y || !CFDateIntervalIntersectsDateInterval(a, b)) return 0;
    double s = x->start > y->start ? x->start : y->start;
    double ex = x->start + x->dur, ey = y->start + y->dur;
    double e = ex < ey ? ex : ey;
    return cfdi_new(s, e - s);
}
u8 CFDateIntervalContainsDate(id di, id date) {
    cfdi_t *d = cfdi_of(di);
    if (!d || !date) return 0;
    double t = CFDateGetAbsoluteTime(date);
    return t >= d->start && t <= d->start + d->dur;
}
