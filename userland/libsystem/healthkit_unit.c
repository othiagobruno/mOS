/*
 * mOS libSystem — HealthKit: HKUnit e HKQuantity.
 *
 * Uma unidade é um produto de fatores (unidade base, prefixo métrico, expoente e, no mol, a massa molar), como no
 * HealthKit: "kcal/hr·kg" = kcal¹·hr⁻¹·kg⁻¹. Cada unidade base tem uma dimensão e uma escala; duas unidades são
 * compatíveis quando a soma das dimensões dos fatores bate, e a conversão é a razão das escalas. As escalas, os textos e
 * as regras de compatibilidade foram medidos no HealthKit do macOS (unidades e conversões, não código):
 *  - massa, comprimento e tempo são as do SI: o J é kg·m²/s², o Pa é kg/m·s², o litro é comprimento³ (1 L = 0,001 m³),
 *    o Hz é tempo⁻¹ (count/min converte para Hz); count e % não têm dimensão
 *    (1 % = 1 count: o HealthKit guarda porcentagem de 0 a 1);
 *  - W, V, S, D, pD, lx, rad/deg, IU, dBASPL, dBHL e appleEffortScore são dimensões próprias (W não converte para J/s);
 *  - o mol leva a massa molar (mol<180.156> = 180,156 g) e é massa;
 *  - temperatura com deslocamento (degC, degF, K) só numa unidade simples; em unidade composta (degC/m) vale só a escala.
 * O texto da unidade é o do HealthKit: fatores do numerador com "·", "/" e o denominador, "1/m" sem numerador e "()"
 * para a unidade vazia; a leitura aceita também "*", parênteses no denominador e expoentes negativos. A ordem dos
 * fatores é a da construção (o HealthKit às vezes reordena; isEqual: compara os fatores, não o texto).
 * Unidade que não se lê e conversão entre unidades incompatíveis levantam NSInvalidArgumentException, como no macOS.
 */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
double floor(double x);

static id cls(const char *n) { return (id)cx_class_named(n); }
static void raise_arg(const char *fmt, const char *a, const char *b) {
    char m[256];
    snprintf(m, sizeof m, fmt, a, b);
    MSG(void, cls("NSException"), "raise:format:", cx_str("NSInvalidArgumentException"), cx_str("%@"), cx_str(m));
}

/* ---------------------------------------------------------------- unidades base */
/* dimensões: massa, comprimento e tempo são as do SI (J = kg·m²/s², Pa = kg/m·s², Hz = 1/s, L = dm³, como no
 * HealthKit); as outras são dimensões à parte, uma por unidade de base */
enum { D_MASS, D_LEN, D_TIME, D_TEMP, D_COND, D_IU, D_DBASPL, D_DBHL, D_VOLT, D_WATT, D_DIOP, D_PDIOP, D_ANG, D_LUX,
       D_EFFORT, D_N };
enum { D_NONE = -1 };
/* escala em unidades de base g, m, s (o kg vale 1000) */
typedef struct { const char *name; signed char mass, len, time, other, prefixable; double scale, offset; } hk_base_t;
#define KG 1000.0
#define VOL(x) ((x) * 0.001)
static const hk_base_t BASES[] = {
    {"g", 1, 0, 0, D_NONE, 1, 1, 0}, {"oz", 1, 0, 0, D_NONE, 0, 28.349523125, 0}, {"lb", 1, 0, 0, D_NONE, 0, 453.59237, 0},
    {"st", 1, 0, 0, D_NONE, 0, 6350.29318, 0}, {"mol", 1, 0, 0, D_NONE, 1, 1, 0},
    {"m", 0, 1, 0, D_NONE, 1, 1, 0}, {"in", 0, 1, 0, D_NONE, 0, 0.0254, 0}, {"ft", 0, 1, 0, D_NONE, 0, 0.3048, 0},
    {"yd", 0, 1, 0, D_NONE, 0, 0.9144, 0}, {"mi", 0, 1, 0, D_NONE, 0, 1609.344, 0},
    {"L", 0, 3, 0, D_NONE, 1, VOL(1), 0}, {"fl_oz_us", 0, 3, 0, D_NONE, 0, VOL(0.0295735295625), 0},
    {"fl_oz_imp", 0, 3, 0, D_NONE, 0, VOL(0.0284130625), 0}, {"pt_us", 0, 3, 0, D_NONE, 0, VOL(0.473176473), 0},
    {"pt_imp", 0, 3, 0, D_NONE, 0, VOL(0.56826125), 0}, {"cup_us", 0, 3, 0, D_NONE, 0, VOL(0.2365882365), 0},
    {"cup_imp", 0, 3, 0, D_NONE, 0, VOL(0.284130625), 0},
    {"Pa", 1, -1, -2, D_NONE, 1, KG, 0}, {"mmHg", 1, -1, -2, D_NONE, 0, KG * 133.32236842105263, 0},
    {"cmAq", 1, -1, -2, D_NONE, 0, KG * 98.06649606299213, 0}, {"atm", 1, -1, -2, D_NONE, 0, KG * 101325, 0},
    {"inHg", 1, -1, -2, D_NONE, 0, KG * 3386.38816, 0},
    {"s", 0, 0, 1, D_NONE, 1, 1, 0}, {"min", 0, 0, 1, D_NONE, 0, 60, 0}, {"hr", 0, 0, 1, D_NONE, 0, 3600, 0},
    {"d", 0, 0, 1, D_NONE, 0, 86400, 0}, {"Hz", 0, 0, -1, D_NONE, 1, 1, 0},
    {"J", 1, 2, -2, D_NONE, 1, KG, 0}, {"kcal", 1, 2, -2, D_NONE, 0, KG * 4184, 0}, {"cal", 1, 2, -2, D_NONE, 0, KG * 4.184, 0},
    {"Cal", 1, 2, -2, D_NONE, 0, KG * 4184, 0},
    {"K", 0, 0, 0, D_TEMP, 0, 1, 0}, {"degC", 0, 0, 0, D_TEMP, 0, 1, 273.15},
    {"degF", 0, 0, 0, D_TEMP, 0, 5.0 / 9.0, 459.67 * 5.0 / 9.0},
    {"S", 0, 0, 0, D_COND, 1, 1, 0}, {"IU", 0, 0, 0, D_IU, 0, 1, 0}, {"count", 0, 0, 0, D_NONE, 0, 1, 0},
    {"%", 0, 0, 0, D_NONE, 0, 1, 0}, {"dBASPL", 0, 0, 0, D_DBASPL, 0, 1, 0}, {"dBHL", 0, 0, 0, D_DBHL, 0, 1, 0},
    {"V", 0, 0, 0, D_VOLT, 1, 1, 0}, {"W", 0, 0, 0, D_WATT, 1, 1, 0}, {"D", 0, 0, 0, D_DIOP, 0, 1, 0},
    {"pD", 0, 0, 0, D_PDIOP, 0, 1, 0}, {"rad", 0, 0, 0, D_ANG, 1, 1, 0}, {"deg", 0, 0, 0, D_ANG, 0, 0.017453292519943295, 0},
    {"lx", 0, 0, 0, D_LUX, 1, 1, 0}, {"appleEffortScore", 0, 0, 0, D_EFFORT, 0, 1, 0},
};
#define NBASES (int)(sizeof BASES / sizeof BASES[0])
/* HKMetricPrefix: None 0, Pico 1, Nano 2, Micro 3, Milli 4, Centi 5, Deci 6, Deca 7, Hecto 8, Kilo 9, Mega 10, Giga 11,
 * Tera 12, Femto 13 */
static const struct { const char *s; double f; } PREFIX[] = {
    {"", 1}, {"p", 1e-12}, {"n", 1e-9}, {"mc", 1e-6}, {"m", 1e-3}, {"c", 1e-2}, {"d", 1e-1}, {"da", 1e1}, {"h", 1e2},
    {"k", 1e3}, {"M", 1e6}, {"G", 1e9}, {"T", 1e12}, {"f", 1e-15},
};
#define NPREFIX (int)(sizeof PREFIX / sizeof PREFIX[0])

typedef struct { short base, prefix, power; double molar; } hk_fac_t;
#define MAXFAC 12
typedef struct { int n; hk_fac_t f[MAXFAC]; } hk_ufac_t;
/* o estado fica logo depois do NSObject (cx_define_class com extra de 8 bytes no HKUnit e 16 no HKQuantity) */
typedef struct { hk_ufac_t *u; } hk_unit_x;
typedef struct { id unit; double value; } hk_qty_x;
static u32 g_off = 8;
#define UX(o) ((hk_unit_x *)((char *)(o) + g_off))
#define QX(o) ((hk_qty_x *)((char *)(o) + g_off))

static int base_named(const char *s, size_t n) {
    for (int i = 0; i < NBASES; i++) if (strlen(BASES[i].name) == n && !strncmp(BASES[i].name, s, n)) return i;
    return -1;
}
static int base_index(const char *name) { return base_named(name, strlen(name)); }
static int same_fac(const hk_fac_t *a, const hk_fac_t *b) { return a->base == b->base && a->prefix == b->prefix && a->molar == b->molar; }
static void add_fac(hk_ufac_t *u, hk_fac_t f) {
    if (!f.power) return;
    for (int i = 0; i < u->n; i++)
        if (same_fac(&u->f[i], &f)) {
            u->f[i].power += f.power;
            if (!u->f[i].power) { for (int j = i; j + 1 < u->n; j++) u->f[j] = u->f[j + 1]; u->n--; }
            return;
        }
    if (u->n < MAXFAC) u->f[u->n++] = f;
}

/* ---------------------------------------------------------------- texto <-> fatores */
static void fmt_molar(double m, char *out, size_t cap) {        /* a forma mais curta que volta ao mesmo double */
    for (int p = 6; p <= 17; p++) {
        snprintf(out, cap, "%.*g", p, m);
        if (strtod(out, 0) == m) return;
    }
}
static void fmt_fac(const hk_fac_t *f, int pw, char *out, size_t cap) {
    size_t n = (size_t)snprintf(out, cap, "%s%s", PREFIX[f->prefix].s, BASES[f->base].name);
    if (!strcmp(BASES[f->base].name, "mol") && n + 2 < cap) {
        char mm[40];
        fmt_molar(f->molar, mm, sizeof mm);
        n += (size_t)snprintf(out + n, cap - n, "<%s>", mm);
    }
    if (pw != 1 && n < cap) snprintf(out + n, cap - n, "^%d", pw);
}
static void unit_string(const hk_ufac_t *u, char *out, size_t cap) {
    size_t n = 0;
    int nnum = 0, nden = 0;
    out[0] = 0;
    for (int i = 0; i < u->n; i++) { if (u->f[i].power > 0) nnum++; else nden++; }
    if (!nnum && !nden) { snprintf(out, cap, "()"); return; }
    if (!nnum) n += (size_t)snprintf(out + n, cap - n, "1");
    int k = 0;
    for (int i = 0; i < u->n && n < cap; i++) {
        if (u->f[i].power < 0) continue;
        char b[64];
        fmt_fac(&u->f[i], u->f[i].power, b, sizeof b);
        n += (size_t)snprintf(out + n, cap - n, "%s%s", k++ ? "\xc2\xb7" : "", b);
    }
    if (nden && n < cap) {
        n += (size_t)snprintf(out + n, cap - n, "/");
        k = 0;
        for (int i = 0; i < u->n && n < cap; i++) {
            if (u->f[i].power > 0) continue;
            char b[64];
            fmt_fac(&u->f[i], -u->f[i].power, b, sizeof b);
            n += (size_t)snprintf(out + n, cap - n, "%s%s", k++ ? "\xc2\xb7" : "", b);
        }
    }
}
/* um nome de unidade ("kcal", "mmol<180.15>", "dam"): primeiro o nome exato, depois prefixo + base que aceita prefixo */
static int parse_name(const char *s, size_t n, hk_fac_t *f) {
    f->molar = 0;
    const char *lt = memchr(s, '<', n);
    size_t nn = lt ? (size_t)(lt - s) : n;
    if (lt) {
        if (s[n - 1] != '>') return 0;
        char mm[48];
        size_t ml = n - nn - 2;
        if (!ml || ml >= sizeof mm) return 0;
        memcpy(mm, lt + 1, ml);
        mm[ml] = 0;
        char *e = 0;
        f->molar = strtod(mm, &e);
        if (!e || *e || f->molar <= 0) return 0;
    }
    int b = base_named(s, nn);
    if (b >= 0) { f->base = (short)b; f->prefix = 0; }
    else {
        b = -1;
        for (int p = 1; p < NPREFIX && b < 0; p++) {
            size_t pl = strlen(PREFIX[p].s);
            if (pl < nn && !strncmp(s, PREFIX[p].s, pl)) {
                int c = base_named(s + pl, nn - pl);
                if (c >= 0 && BASES[c].prefixable) { b = c; f->prefix = (short)p; }
            }
        }
        if (b < 0) return 0;
        f->base = (short)b;
    }
    int is_mol = !strcmp(BASES[f->base].name, "mol");
    if (is_mol != (lt != 0)) return 0;                           /* mol sempre com <massa molar>, só ele */
    return 1;
}
static int parse_unit(const char *s, hk_ufac_t *u) {
    u->n = 0;
    int sign = 1, depth = 0, any = 0;
    const char *p = s;
    while (*p == ' ') p++;
    if (!strcmp(p, "()")) return 1;
    while (*p) {
        if (*p == ' ') { p++; continue; }
        if (*p == '*') { p++; continue; }
        if ((unsigned char)p[0] == 0xc2 && (unsigned char)p[1] == 0xb7) { p += 2; continue; }
        if (*p == '/') { if (sign < 0) return 0; sign = -1; p++; continue; }
        if (*p == '(') { depth++; p++; continue; }
        if (*p == ')') { if (!depth--) return 0; p++; continue; }
        if (*p == '1' && (p[1] == '/' || !p[1] || p[1] == ' ')) { p++; any = 1; continue; }
        const char *st = p;
        while (*p && *p != '*' && *p != '/' && *p != '^' && *p != '(' && *p != ')' && *p != ' ' && !((unsigned char)*p == 0xc2)) {
            if (*p == '<') { while (*p && *p != '>') p++; if (*p == '>') p++; continue; }
            p++;
        }
        if (p == st) return 0;
        hk_fac_t f;
        if (!parse_name(st, (size_t)(p - st), &f)) return 0;
        int pw = 1;
        if (*p == '^') {
            p++;
            char *e = 0;
            long v = strtol(p, &e, 10);
            if (e == p) return 0;
            pw = (int)v;
            p = e;
        }
        f.power = (short)(pw * sign);
        add_fac(u, f);
        any = 1;
    }
    return any && !depth;
}
static double fac_scale(const hk_fac_t *f) {
    double b = !strcmp(BASES[f->base].name, "mol") ? f->molar : BASES[f->base].scale;
    double one = b * PREFIX[f->prefix].f, r = 1;
    int n = f->power < 0 ? -f->power : f->power;
    for (int i = 0; i < n; i++) r *= one;
    return f->power < 0 ? 1 / r : r;
}
static double unit_scale(const hk_ufac_t *u) { double r = 1; for (int i = 0; i < u->n; i++) r *= fac_scale(&u->f[i]); return r; }
static void unit_dims(const hk_ufac_t *u, int *dims) {
    memset(dims, 0, sizeof(int) * D_N);
    for (int i = 0; i < u->n; i++) {
        const hk_base_t *b = &BASES[u->f[i].base];
        int p = u->f[i].power;
        dims[D_MASS] += b->mass * p;
        dims[D_LEN] += b->len * p;
        dims[D_TIME] += b->time * p;
        if (b->other != D_NONE) dims[b->other] += p;
    }
}
static int compatible(const hk_ufac_t *a, const hk_ufac_t *b) {
    int da[D_N], db[D_N];
    unit_dims(a, da);
    unit_dims(b, db);
    return !memcmp(da, db, sizeof da);
}
/* temperatura simples (degC, degF, K com expoente 1): a única com deslocamento */
static const hk_base_t *temp_base(const hk_ufac_t *u) {
    if (u->n != 1 || u->f[0].power != 1 || u->f[0].prefix) return 0;
    const hk_base_t *b = &BASES[u->f[0].base];
    return b->other == D_TEMP ? b : 0;
}
static double convert(double v, const hk_ufac_t *from, const hk_ufac_t *to) {
    const hk_base_t *ta = temp_base(from), *tb = temp_base(to);
    if (ta && tb) return (v * ta->scale + ta->offset - tb->offset) / tb->scale;
    return v * (unit_scale(from) / unit_scale(to));
}
static u64 unit_hash(const hk_ufac_t *u) {
    u64 h = 0;
    for (int i = 0; i < u->n; i++) h += ((u64)(u->f[i].base + 1) * 1000003u) ^ ((u64)(u->f[i].prefix + 1) * 7919u) ^ (u64)(u->f[i].power * 31);
    return h;
}
static int unit_same(const hk_ufac_t *a, const hk_ufac_t *b) {
    if (a->n != b->n) return 0;
    for (int i = 0; i < a->n; i++) {
        int ok = 0;
        for (int j = 0; j < b->n && !ok; j++) ok = same_fac(&a->f[i], &b->f[j]) && a->f[i].power == b->f[j].power;
        if (!ok) return 0;
    }
    return 1;
}

/* ---------------------------------------------------------------- HKUnit */
static cx_class_t *g_unit, *g_qty;
static id g_units;                                               /* texto -> HKUnit: as unidades são imutáveis e únicas */
static hk_ufac_t *ufac(id u) { return u ? UX(u)->u : 0; }
static id unit_from(const hk_ufac_t *u) {
    char s[256];
    unit_string(u, s, sizeof s);
    id key = cx_str(s);
    if (!g_units) g_units = objc_retain(MSG0(id, cls("NSMutableDictionary"), "dictionary"));
    id o = MSG(id, g_units, "objectForKey:", key);
    if (o) return o;
    o = MSG0(id, (id)g_unit, "alloc");
    hk_ufac_t *c = malloc(sizeof *c);
    *c = *u;
    UX(o)->u = c;
    MSG(void, g_units, "setObject:forKey:", o, key);
    objc_release(o);
    return o;
}
static id unit_simple(const char *base, int prefix, double molar) {
    hk_ufac_t u = {0};
    hk_fac_t f = {(short)base_index(base), (short)prefix, 1, molar};
    if (f.base < 0) return 0;
    add_fac(&u, f);
    return unit_from(&u);
}
id cx_hk_unit_named(const char *s) {                              /* para healthkit_classes.c (unidade canônica dos tipos) */
    hk_ufac_t u;
    if (!s || !parse_unit(s, &u)) return 0;
    return unit_from(&u);
}
static id u_from_string(id k, SEL c, id str) {
    (void)k; (void)c;
    hk_ufac_t u;
    const char *s = str && cx_is_str(str) ? cx_cstr(str) : 0;
    if (!s || !parse_unit(s, &u)) { raise_arg("Unable to parse factorization string %s%s", s ? s : "(null)", ""); return 0; }
    return unit_from(&u);
}
static id u_string(id s, SEL c) { (void)c; char b[256]; hk_ufac_t *u = ufac(s); if (!u) return cx_str("()"); unit_string(u, b, sizeof b); return cx_str(b); }
static BOOL u_is_null(id s, SEL c) { (void)c; hk_ufac_t *u = ufac(s); return !u || !u->n; }
static BOOL u_equal(id s, SEL c, id o) {
    (void)c;
    if (s == o) return YES;
    if (!o || !cx_is_subclass(object_getClass(o), g_unit)) return NO;
    hk_ufac_t *a = ufac(s), *b = ufac(o);
    return a && b && unit_same(a, b);
}
static u64 u_hash(id s, SEL c) { (void)c; hk_ufac_t *u = ufac(s); return u ? unit_hash(u) : 0; }
static id u_copy(id s, SEL c, void *z) { (void)c; (void)z; return objc_retain(s); }
static void u_encode(id s, SEL c, id coder) { (void)c; if (coder) MSG(void, coder, "encodeObject:forKey:", u_string(s, 0), cx_str("HKUnitString")); }
static id u_decode(id s, SEL c, id coder) {
    (void)c;
    id str = coder ? MSG(id, coder, "decodeObjectForKey:", cx_str("HKUnitString")) : 0;
    hk_ufac_t u = {0};
    if (str && cx_is_str(str) && !parse_unit(cx_cstr(str), &u)) u.n = 0;
    hk_ufac_t *cp = malloc(sizeof *cp);
    *cp = u;
    UX(s)->u = cp;
    return s;
}
static BOOL u_secure(id k, SEL c) { (void)k; (void)c; return YES; }
static id u_init(id s, SEL c) { (void)c; if (s && !ufac(s)) { hk_ufac_t *cp = calloc(1, sizeof *cp); UX(s)->u = cp; } return s; }

static id u_mul(id s, SEL c, id o) {
    (void)c;
    hk_ufac_t r = *ufac(s), *b = ufac(o);
    for (int i = 0; b && i < b->n; i++) add_fac(&r, b->f[i]);
    return unit_from(&r);
}
static id u_div(id s, SEL c, id o) {
    (void)c;
    hk_ufac_t r = *ufac(s), *b = ufac(o);
    for (int i = 0; b && i < b->n; i++) { hk_fac_t f = b->f[i]; f.power = (short)-f.power; add_fac(&r, f); }
    return unit_from(&r);
}
static id u_pow(id s, SEL c, long p) {
    (void)c;
    hk_ufac_t r = {0}, *a = ufac(s);
    for (int i = 0; p && i < a->n; i++) { hk_fac_t f = a->f[i]; f.power = (short)(f.power * p); add_fac(&r, f); }
    return unit_from(&r);
}
static id u_recip(id s, SEL c) { return u_pow(s, c, -1); }

/* fábricas sem prefixo e com prefixo */
#define UF(fn, base) static id fn(id k, SEL c) { (void)k; (void)c; return unit_simple(base, 0, 0); }
#define UFP(fn, base) static id fn(id k, SEL c, long p) { (void)k; (void)c; return unit_simple(base, p >= 0 && p < NPREFIX ? (int)p : 0, 0); }
UF(u_gram, "g") UF(u_ounce, "oz") UF(u_pound, "lb") UF(u_stone, "st") UF(u_meter, "m") UF(u_inch, "in") UF(u_foot, "ft")
UF(u_yard, "yd") UF(u_mile, "mi") UF(u_liter, "L") UF(u_floz_us, "fl_oz_us") UF(u_floz_imp, "fl_oz_imp") UF(u_pt_us, "pt_us")
UF(u_pt_imp, "pt_imp") UF(u_cup_us, "cup_us") UF(u_cup_imp, "cup_imp") UF(u_pascal, "Pa") UF(u_mmhg, "mmHg") UF(u_cmaq, "cmAq")
UF(u_atm, "atm") UF(u_dbaspl, "dBASPL") UF(u_inhg, "inHg") UF(u_second, "s") UF(u_minute, "min") UF(u_hour, "hr") UF(u_day, "d")
UF(u_joule, "J") UF(u_kcal, "kcal") UF(u_cal, "cal") UF(u_bigcal, "Cal") UF(u_degc, "degC") UF(u_degf, "degF") UF(u_kelvin, "K")
UF(u_siemen, "S") UF(u_iu, "IU") UF(u_count, "count") UF(u_percent, "%") UF(u_dbhl, "dBHL") UF(u_hertz, "Hz") UF(u_volt, "V")
UF(u_watt, "W") UF(u_diopter, "D") UF(u_pdiopter, "pD") UF(u_rad, "rad") UF(u_deg, "deg") UF(u_lux, "lx")
UF(u_effort, "appleEffortScore")
UFP(u_gram_p, "g") UFP(u_meter_p, "m") UFP(u_liter_p, "L") UFP(u_pascal_p, "Pa") UFP(u_second_p, "s") UFP(u_joule_p, "J")
UFP(u_siemen_p, "S") UFP(u_hertz_p, "Hz") UFP(u_volt_p, "V") UFP(u_watt_p, "W") UFP(u_rad_p, "rad") UFP(u_lux_p, "lx")
static id u_mole_p(id k, SEL c, long p, double m) { (void)k; (void)c; return unit_simple("mol", p >= 0 && p < NPREFIX ? (int)p : 0, m); }
static id u_mole(id k, SEL c, double m) { (void)k; (void)c; return unit_simple("mol", 0, m); }

/* NSMassFormatterUnit, NSLengthFormatterUnit, NSEnergyFormatterUnit <-> HKUnit (sem correspondência: nil / exceção) */
static const struct { long fu; const char *u; } FMT_MASS[] = {{11, "g"}, {14, "kg"}, {1537, "oz"}, {1538, "lb"}, {1539, "st"}};
static const struct { long fu; const char *u; } FMT_LEN[] = {{8, "mm"}, {9, "cm"}, {11, "m"}, {14, "km"}, {1281, "in"}, {1282, "ft"}, {1283, "yd"}, {1284, "mi"}};
static const struct { long fu; const char *u; } FMT_EN[] = {{11, "J"}, {14, "kJ"}, {1793, "cal"}, {1794, "kcal"}};
#define FMT_FROM(fn, T) static id fn(id k, SEL c, long fu) { (void)k; (void)c; \
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++) if (T[i].fu == fu) return cx_hk_unit_named(T[i].u); return 0; }
#define FMT_TO(fn, T, what) static long fn(id k, SEL c, id u) { (void)k; (void)c; \
    for (size_t i = 0; i < sizeof T / sizeof T[0]; i++) if (u && u_equal(cx_hk_unit_named(T[i].u), 0, u)) return T[i].fu; \
    raise_arg("No mapping for unit %s to %s", u ? cx_cstr(u_string(u, 0)) : "(null)", what); return 0; }
FMT_FROM(u_from_mass, FMT_MASS) FMT_FROM(u_from_len, FMT_LEN) FMT_FROM(u_from_en, FMT_EN)
FMT_TO(u_to_mass, FMT_MASS, "NSMassFormatterUnit") FMT_TO(u_to_len, FMT_LEN, "NSLengthFormatterUnit")
FMT_TO(u_to_en, FMT_EN, "NSEnergyFormatterUnit")

/* ---------------------------------------------------------------- HKQuantity */
static id q_new(id k, SEL c, id unit, double v) {
    (void)c;
    id o = MSG0(id, k ? k : (id)g_qty, "alloc");
    QX(o)->unit = unit ? objc_retain(unit) : objc_retain(unit_simple("count", 0, 0));
    QX(o)->value = v;
    return objc_autorelease(o);
}
id cx_hk_quantity(id unit, double v) { return q_new((id)g_qty, 0, unit, v); }
static id q_unit(id s, SEL c) { (void)c; return QX(s)->unit; }
static double q_rawvalue(id s, SEL c) { (void)c; return QX(s)->value; }
static BOOL q_compat(id s, SEL c, id u) { (void)c; return u && ufac(u) && compatible(ufac(QX(s)->unit), ufac(u)); }
static double q_value(id s, SEL c, id u) {
    (void)c;
    hk_qty_x *q = QX(s);
    if (!u || !compatible(ufac(q->unit), ufac(u))) {
        char a[128], b[128];
        unit_string(ufac(q->unit), a, sizeof a);
        if (u) unit_string(ufac(u), b, sizeof b); else snprintf(b, sizeof b, "(null)");
        raise_arg("Attempt to convert incompatible units: %s, %s", a, b);
        return 0;
    }
    return convert(q->value, ufac(q->unit), ufac(u));
}
double cx_hk_quantity_value(id q, id unit) { return q_value(q, 0, unit); }
static long q_compare(id s, SEL c, id o) {
    (void)c;
    double a = QX(s)->value, b = q_value(o, 0, QX(s)->unit);
    return a < b ? -1 : a > b ? 1 : 0;
}
static BOOL q_equal(id s, SEL c, id o) {
    (void)c;
    if (s == o) return YES;
    if (!o || !cx_is_subclass(object_getClass(o), g_qty)) return NO;
    if (!q_compat(o, 0, QX(s)->unit)) return NO;
    return q_compare(s, 0, o) == 0;
}
static u64 q_hash(id s, SEL c) {
    (void)c;
    int d[D_N];
    unit_dims(ufac(QX(s)->unit), d);
    u64 h = 0;
    for (int i = 0; i < D_N; i++) h = h * 31 + (u64)(d[i] + 64);
    return h;
}
static id q_desc(id s, SEL c) {
    (void)c;
    hk_qty_x *q = QX(s);
    char u[200], b[256];
    unit_string(ufac(q->unit), u, sizeof u);
    snprintf(b, sizeof b, "%g %s", q->value, u);
    return cx_str(b);
}
static id q_copy(id s, SEL c, void *z) { (void)c; (void)z; return objc_retain(s); }
static void q_encode(id s, SEL c, id coder) {
    (void)c;
    if (!coder) return;
    MSG(void, coder, "encodeObject:forKey:", QX(s)->unit, cx_str("HKQuantityUnit"));
    MSG(void, coder, "encodeDouble:forKey:", QX(s)->value, cx_str("HKQuantityValue"));
}
static id q_decode(id s, SEL c, id coder) {
    (void)c;
    if (!s || !coder) return s;
    id u = MSG(id, coder, "decodeObjectForKey:", cx_str("HKQuantityUnit"));
    QX(s)->unit = objc_retain(u ? u : unit_simple("count", 0, 0));
    QX(s)->value = MSG(double, coder, "decodeDoubleForKey:", cx_str("HKQuantityValue"));
    return s;
}
static void q_dealloc(id s, SEL c) {
    (void)c;
    if (QX(s)->unit) objc_release(QX(s)->unit);
    QX(s)->unit = 0;
    IMP d = cx_lookup(cx_class_named("NSObject"), sel_registerName("dealloc"));   /* [super dealloc] */
    if (d) ((void (*)(id, SEL))d)(s, sel_registerName("dealloc"));
}

void cx_healthkit_unit_init(void) {
    g_unit = cx_class_named("HKUnit");
    g_qty = cx_class_named("HKQuantity");
    if (!g_unit || !g_qty) return;
    g_off = cx_instance_size(cx_class_named("NSObject"));
    cx_class_t *k = g_unit;
    cx_add_cmethod(k, "unitFromString:", (void *)u_from_string);
    cx_add_method(k, "unitString", (void *)u_string);
    cx_add_method(k, "description", (void *)u_string);
    cx_add_method(k, "init", (void *)u_init);
    cx_add_method(k, "isNull", (void *)u_is_null);
    cx_add_method(k, "isEqual:", (void *)u_equal);
    cx_add_method(k, "hash", (void *)u_hash);
    cx_add_method(k, "copyWithZone:", (void *)u_copy);
    cx_add_method(k, "encodeWithCoder:", (void *)u_encode);
    cx_add_method(k, "initWithCoder:", (void *)u_decode);
    cx_add_cmethod(k, "supportsSecureCoding", (void *)u_secure);
    cx_add_method(k, "unitMultipliedByUnit:", (void *)u_mul);
    cx_add_method(k, "unitDividedByUnit:", (void *)u_div);
    cx_add_method(k, "unitRaisedToPower:", (void *)u_pow);
    cx_add_method(k, "reciprocalUnit", (void *)u_recip);
    static const struct { const char *sel; void *imp; } F[] = {
        {"gramUnit", u_gram}, {"ounceUnit", u_ounce}, {"poundUnit", u_pound}, {"stoneUnit", u_stone}, {"meterUnit", u_meter},
        {"inchUnit", u_inch}, {"footUnit", u_foot}, {"yardUnit", u_yard}, {"mileUnit", u_mile}, {"literUnit", u_liter},
        {"fluidOunceUSUnit", u_floz_us}, {"fluidOunceImperialUnit", u_floz_imp}, {"pintUSUnit", u_pt_us},
        {"pintImperialUnit", u_pt_imp}, {"cupUSUnit", u_cup_us}, {"cupImperialUnit", u_cup_imp}, {"pascalUnit", u_pascal},
        {"millimeterOfMercuryUnit", u_mmhg}, {"centimeterOfWaterUnit", u_cmaq}, {"atmosphereUnit", u_atm},
        {"decibelAWeightedSoundPressureLevelUnit", u_dbaspl}, {"inchesOfMercuryUnit", u_inhg}, {"secondUnit", u_second},
        {"minuteUnit", u_minute}, {"hourUnit", u_hour}, {"dayUnit", u_day}, {"jouleUnit", u_joule},
        {"kilocalorieUnit", u_kcal}, {"smallCalorieUnit", u_cal}, {"largeCalorieUnit", u_bigcal}, {"calorieUnit", u_cal},
        {"degreeCelsiusUnit", u_degc}, {"degreeFahrenheitUnit", u_degf}, {"kelvinUnit", u_kelvin}, {"siemenUnit", u_siemen},
        {"internationalUnit", u_iu}, {"countUnit", u_count}, {"percentUnit", u_percent}, {"decibelHearingLevelUnit", u_dbhl},
        {"hertzUnit", u_hertz}, {"voltUnit", u_volt}, {"wattUnit", u_watt}, {"diopterUnit", u_diopter},
        {"prismDiopterUnit", u_pdiopter}, {"radianAngleUnit", u_rad}, {"degreeAngleUnit", u_deg}, {"luxUnit", u_lux},
        {"appleEffortScoreUnit", u_effort},
        {"gramUnitWithMetricPrefix:", u_gram_p}, {"meterUnitWithMetricPrefix:", u_meter_p}, {"literUnitWithMetricPrefix:", u_liter_p},
        {"pascalUnitWithMetricPrefix:", u_pascal_p}, {"secondUnitWithMetricPrefix:", u_second_p},
        {"jouleUnitWithMetricPrefix:", u_joule_p}, {"siemenUnitWithMetricPrefix:", u_siemen_p},
        {"hertzUnitWithMetricPrefix:", u_hertz_p}, {"voltUnitWithMetricPrefix:", u_volt_p}, {"wattUnitWithMetricPrefix:", u_watt_p},
        {"radianAngleUnitWithMetricPrefix:", u_rad_p}, {"luxUnitWithMetricPrefix:", u_lux_p},
        {"moleUnitWithMetricPrefix:molarMass:", u_mole_p}, {"moleUnitWithMolarMass:", u_mole},
        {"unitFromMassFormatterUnit:", u_from_mass}, {"unitFromLengthFormatterUnit:", u_from_len},
        {"unitFromEnergyFormatterUnit:", u_from_en}, {"massFormatterUnitFromUnit:", u_to_mass},
        {"lengthFormatterUnitFromUnit:", u_to_len}, {"energyFormatterUnitFromUnit:", u_to_en},
    };
    for (size_t i = 0; i < sizeof F / sizeof F[0]; i++) cx_add_cmethod(k, F[i].sel, F[i].imp);

    k = g_qty;
    cx_add_cmethod(k, "quantityWithUnit:doubleValue:", (void *)q_new);
    cx_add_method(k, "isCompatibleWithUnit:", (void *)q_compat);
    cx_add_method(k, "_unit", (void *)q_unit);
    cx_add_method(k, "_value", (void *)q_rawvalue);
    cx_add_method(k, "doubleValueForUnit:", (void *)q_value);
    cx_add_method(k, "compare:", (void *)q_compare);
    cx_add_method(k, "isEqual:", (void *)q_equal);
    cx_add_method(k, "hash", (void *)q_hash);
    cx_add_method(k, "description", (void *)q_desc);
    cx_add_method(k, "copyWithZone:", (void *)q_copy);
    cx_add_method(k, "encodeWithCoder:", (void *)q_encode);
    cx_add_method(k, "initWithCoder:", (void *)q_decode);
    cx_add_cmethod(k, "supportsSecureCoding", (void *)u_secure);
    cx_add_method(k, "dealloc", (void *)q_dealloc);
}
