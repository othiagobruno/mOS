/* Intl (ECMA-402): NumberFormat, DateTimeFormat, Collator, PluralRules, RelativeTimeFormat, ListFormat, Locale,
 * Segmenter, DisplayNames, getCanonicalLocales e supportedValuesOf, e os toLocale*String de Number, Date e String
 * por cima deles.
 *
 * Escrito a partir da especificação (ECMA-402, 11ª edição) e dos padrões de formato do CLDR para os idiomas que o
 * Horizonte atende (en, pt, es, fr, de, it, com as regiões mais comuns). Os nomes de meses e dias e os separadores
 * são dados de locale, não código. Cada objeto guarda o estado resolvido numa struct C dentro de um ArrayBuffer
 * (u.prim), que o coletor marca como qualquer valor.
 *
 * Fora do escopo por enquanto: calendários que não o gregoriano, sistemas de numeração que não o latn, fusos com
 * regras de horário de verão fora das dos EUA e da UE, e as tabelas completas de moedas e unidades do CLDR. */
#include "js_int.h"

#define NATIVE(name) static jsv name(jsv thisv, int argc, jsv *argv, jsobj *self, int flags)
#define TRYV(x) do { if ((x) == JS_EXC) return JS_EXC; } while (0)
#define UNUSED_ARGS (void)thisv; (void)argc; (void)argv; (void)self; (void)flags

#define NBSP "\xC2\xA0"
#define NNBSP "\xE2\x80\xAF"

/* ============================================================ dados de locale */
typedef struct {
    const char *lang, *region;     /* "pt", "BR" */
    const char *dec, *grp;         /* separador decimal e de milhar */
    u8 mingrp;                     /* dígitos inteiros mínimos para agrupar (es, pt-PT: 2) */
    u8 cur_pos;                    /* 0: $1 | 1: R$ 1 | 2: 1 € */
    const char *pct;               /* entre o número e o % */
    u8 mdy;                        /* data numérica mês/dia/ano */
    const char *dsep;              /* separador da data numérica */
    u8 pad_dm;                     /* dia e mês com 2 dígitos na data numérica */
    u8 short_y2, short_pad;        /* dateStyle short: ano com 2 dígitos; dia/mês com 2 dígitos */
    u8 h12, pad_h;                 /* relógio de 12 h; hora com 2 dígitos no de 24 h */
    const char *dt_join;           /* entre data e hora numéricas */
    const char *dt_at;             /* entre data por extenso e hora */
    const char *p_long, *p_wlong, *p_medium, *p_my, *p_md;   /* padrões: {W} dia da semana, {d} dia, {M} mês, {y} ano */
    const char *const *months, *const *months_s, *const *wdays, *const *wdays_s;
    const char *am, *pm;
    const char *and_, *or_;
    u8 oxford;                     /* vírgula antes do "and" */
} loc_t;

static const char *const en_m[12] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
static const char *const en_ms[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
static const char *const en_w[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
static const char *const en_ws[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char *const pt_m[12] = {"janeiro", "fevereiro", "março", "abril", "maio", "junho", "julho", "agosto", "setembro", "outubro", "novembro", "dezembro"};
static const char *const pt_ms[12] = {"jan.", "fev.", "mar.", "abr.", "mai.", "jun.", "jul.", "ago.", "set.", "out.", "nov.", "dez."};
static const char *const pt_w[7] = {"domingo", "segunda-feira", "terça-feira", "quarta-feira", "quinta-feira", "sexta-feira", "sábado"};
static const char *const pt_ws[7] = {"dom.", "seg.", "ter.", "qua.", "qui.", "sex.", "sáb."};
static const char *const es_m[12] = {"enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre"};
static const char *const es_ms[12] = {"ene", "feb", "mar", "abr", "may", "jun", "jul", "ago", "sept", "oct", "nov", "dic"};
static const char *const es_w[7] = {"domingo", "lunes", "martes", "miércoles", "jueves", "viernes", "sábado"};
static const char *const es_ws[7] = {"dom", "lun", "mar", "mié", "jue", "vie", "sáb"};
static const char *const fr_m[12] = {"janvier", "février", "mars", "avril", "mai", "juin", "juillet", "août", "septembre", "octobre", "novembre", "décembre"};
static const char *const fr_ms[12] = {"janv.", "févr.", "mars", "avr.", "mai", "juin", "juil.", "août", "sept.", "oct.", "nov.", "déc."};
static const char *const fr_w[7] = {"dimanche", "lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi"};
static const char *const fr_ws[7] = {"dim.", "lun.", "mar.", "mer.", "jeu.", "ven.", "sam."};
static const char *const de_m[12] = {"Januar", "Februar", "März", "April", "Mai", "Juni", "Juli", "August", "September", "Oktober", "November", "Dezember"};
static const char *const de_ms[12] = {"Jan.", "Feb.", "März", "Apr.", "Mai", "Juni", "Juli", "Aug.", "Sept.", "Okt.", "Nov.", "Dez."};
static const char *const de_w[7] = {"Sonntag", "Montag", "Dienstag", "Mittwoch", "Donnerstag", "Freitag", "Samstag"};
static const char *const de_ws[7] = {"So.", "Mo.", "Di.", "Mi.", "Do.", "Fr.", "Sa."};
static const char *const it_m[12] = {"gennaio", "febbraio", "marzo", "aprile", "maggio", "giugno", "luglio", "agosto", "settembre", "ottobre", "novembre", "dicembre"};
static const char *const it_ms[12] = {"gen", "feb", "mar", "apr", "mag", "giu", "lug", "ago", "set", "ott", "nov", "dic"};
static const char *const it_w[7] = {"domenica", "lunedì", "martedì", "mercoledì", "giovedì", "venerdì", "sabato"};
static const char *const it_ws[7] = {"dom", "lun", "mar", "mer", "gio", "ven", "sab"};

static const loc_t LOCS[] = {
    {"pt", "BR", ",", ".", 1, 1, "", 0, "/", 1, 0, 0, 0, 1, ", ", " às ",
     "{d} de {M} de {y}", "{W}, {d} de {M} de {y}", "{d} de {M} de {y}", "{M} de {y}", "{d} de {M}",
     pt_m, pt_ms, pt_w, pt_ws, "AM", "PM", "e", "ou", 0},
    {"en", "US", ".", ",", 1, 0, "", 1, "/", 0, 1, 0, 1, 0, ", ", " at ",
     "{M} {d}, {y}", "{W}, {M} {d}, {y}", "{M} {d}, {y}", "{M} {y}", "{M} {d}",
     en_m, en_ms, en_w, en_ws, "AM", "PM", "and", "or", 1},
    {"en", "GB", ".", ",", 1, 0, "", 0, "/", 1, 0, 0, 0, 1, ", ", " at ",
     "{d} {M} {y}", "{W} {d} {M} {y}", "{d} {M} {y}", "{M} {y}", "{d} {M}",
     en_m, en_ms, en_w, en_ws, "am", "pm", "and", "or", 0},
    {"pt", "PT", ",", NBSP, 2, 2, "", 0, "/", 1, 0, 0, 0, 1, ", ", " às ",
     "{d} de {M} de {y}", "{W}, {d} de {M} de {y}", "{d}/{M}/{y}", "{M} de {y}", "{d} de {M}",
     pt_m, pt_ms, pt_w, pt_ws, "da manhã", "da tarde", "e", "ou", 0},
    {"es", "ES", ",", ".", 2, 2, NBSP, 0, "/", 0, 1, 0, 0, 0, ", ", ", ",
     "{d} de {M} de {y}", "{W}, {d} de {M} de {y}", "{d} {M} {y}", "{M} de {y}", "{d} de {M}",
     es_m, es_ms, es_w, es_ws, "a." NBSP "m.", "p." NBSP "m.", "y", "o", 0},
    {"fr", "FR", ",", NNBSP, 1, 2, NNBSP, 0, "/", 1, 0, 0, 0, 1, " ", " à ",
     "{d} {M} {y}", "{W} {d} {M} {y}", "{d} {M} {y}", "{M} {y}", "{d} {M}",
     fr_m, fr_ms, fr_w, fr_ws, "AM", "PM", "et", "ou", 0},
    {"de", "DE", ",", ".", 1, 2, NBSP, 0, ".", 0, 1, 1, 0, 1, ", ", " um ",
     "{d}. {M} {y}", "{W}, {d}. {M} {y}", "{dd}.{MM}.{y}", "{M} {y}", "{d}. {M}",
     de_m, de_ms, de_w, de_ws, "AM", "PM", "und", "oder", 0},
    {"it", "IT", ",", ".", 1, 2, "", 0, "/", 0, 1, 1, 0, 1, ", ", " alle ore ",
     "{d} {M} {y}", "{W} {d} {M} {y}", "{d} {M} {y}", "{M} {y}", "{d} {M}",
     it_m, it_ms, it_w, it_ws, "AM", "PM", "e", "o", 0},
};
#define NLOCS ((int)(sizeof LOCS / sizeof LOCS[0]))

static const loc_t *loc_find(const char *lang, const char *region) {
    const loc_t *first = NULL;
    for (int i = 0; i < NLOCS; i++) {
        if (strcmp(LOCS[i].lang, lang)) continue;
        if (!first) first = &LOCS[i];
        if (region && *region && !strcmp(LOCS[i].region, region)) return &LOCS[i];
    }
    /* en-CA, en-AU...: o en-GB é mais perto do que o en-US fora dos EUA, menos no Canadá e nas Filipinas */
    if (first && region && *region && !strcmp(lang, "en") && strcmp(region, "CA") && strcmp(region, "PH")) return &LOCS[2];
    return first;
}

/* ============================================================ etiquetas de idioma (BCP 47) */
static bool is_alpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static bool is_alnum(char c) { return is_alpha(c) || (c >= '0' && c <= '9'); }
static char lowc(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static char upc(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }

typedef struct { char lang[9], script[5], region[4]; char tag[48]; } ltag_t;

/* IsStructurallyValidLanguageTag + CanonicalizeUnicodeLocaleId, só com a parte que usamos: idioma, escrita e
 * região; variantes e extensões ficam fora da etiqueta resolvida (ResolveLocale também tira as que não atende) */
static bool ltag_parse(const char *s, int n, ltag_t *t) {
    memset(t, 0, sizeof *t);
    int i = 0, k = 0;
    while (i < n && is_alpha(s[i]) && k < 8) t->lang[k++] = lowc(s[i++]);
    if (k < 2 || k == 4 || (i < n && s[i] != '-' && s[i] != '_')) return false;
    if (!strcmp(t->lang, "root")) return false;
    int part = 0;
    while (i < n) {
        if (s[i] != '-' && s[i] != '_') return false;
        i++;
        int st = i;
        while (i < n && is_alnum(s[i])) i++;
        int len = i - st;
        if (len < 1 || len > 8) return false;
        if (len == 1) {   /* extensão (u-, t-, x-): sintaxe só conferida por cima */
            while (i < n) { i++; int s2 = i; while (i < n && is_alnum(s[i])) i++; if (i - s2 < 1 || i - s2 > 8) return false; }
            break;
        }
        if (part == 0 && len == 4 && is_alpha(s[st])) {
            for (int q = 0; q < 4; q++) t->script[q] = q ? lowc(s[st + q]) : upc(s[st + q]);
            part = 1;
        } else if (part <= 1 && ((len == 2 && is_alpha(s[st]) && is_alpha(s[st + 1])) || (len == 3 && s[st] >= '0' && s[st] <= '9'))) {
            for (int q = 0; q < len; q++) t->region[q] = upc(s[st + q]);
            part = 2;
        } else if (len >= 5 || (len == 4 && s[st] >= '0' && s[st] <= '9')) {
            part = 3;   /* variante */
        } else return false;
    }
    /* apelidos comuns (CLDR) */
    if (!strcmp(t->lang, "iw")) strcpy(t->lang, "he");
    else if (!strcmp(t->lang, "in")) strcpy(t->lang, "id");
    else if (!strcmp(t->lang, "ji")) strcpy(t->lang, "yi");
    snprintf(t->tag, sizeof t->tag, "%s%s%s%s%s", t->lang, t->script[0] ? "-" : "", t->script, t->region[0] ? "-" : "", t->region);
    return true;
}

/* CanonicalizeLocaleList: undefined → [], string → [string], senão a lista (iterável por índices) */
static int locale_list(jsv locales, ltag_t *out, int cap) {
    if (locales == JS_UNDEF) return 0;
    int n = 0;
    if (jv_isstr(locales)) {
        jsstr *s = jv_s(locales);
        if (!ltag_parse(s->d, (int)s->len, &out[0])) { js_throw_err(E_RANGE, "Etiqueta de idioma inválida: %s", s->d); return -1; }
        return 1;
    }
    jsv o = js_toobj(locales);
    if (o == JS_EXC) return -1;
    u32 len = js_lengthof(o);
    if (js_pending()) return -1;
    for (u32 i = 0; i < len && n < cap; i++) {
        jsv v = js_getidx(o, i);
        if (v == JS_EXC) return -1;
        if (v == JS_UNDEF) continue;
        if (!jv_isstr(v) && !jv_isobj(v)) { js_throw_err(E_TYPE, "Etiqueta de idioma deve ser string ou objeto"); return -1; }
        jsstr *s = js_tostr(v);
        if (!s) return -1;
        ltag_t t;
        if (!ltag_parse(s->d, (int)s->len, &t)) { js_throw_err(E_RANGE, "Etiqueta de idioma inválida: %s", s->d); return -1; }
        bool dup = false;
        for (int q = 0; q < n; q++) if (!strcmp(out[q].tag, t.tag)) dup = true;
        if (!dup) out[n++] = t;
    }
    return n;
}

static const char *default_lang = "pt", *default_region = "BR";

/* ResolveLocale (lookup): o primeiro pedido cujo idioma temos; senão o idioma padrão do sistema */
static int resolve_locale(jsv locales, char *tag, int cap, const loc_t **L) {
    ltag_t ts[16];
    int n = locale_list(locales, ts, 16);
    if (n < 0) return -1;
    for (int i = 0; i < n; i++) {
        const loc_t *l = loc_find(ts[i].lang, ts[i].region);
        if (!l) continue;
        *L = l;
        snprintf(tag, cap, "%s", ts[i].tag);
        return 0;
    }
    *L = loc_find(default_lang, default_region);
    snprintf(tag, cap, "%s-%s", default_lang, default_region);
    return 0;
}

/* ============================================================ GetOption */
/* devolve o índice do valor em vals (separados por '|'), def se undefined, -1 com RangeError se inválido, -2 em
 * exceção */
static int opt_enum(jsv opts, const char *name, const char *vals, int def) {
    if (!jv_isobj(opts)) return def;
    jsv v = js_getn(opts, name);
    if (v == JS_EXC) return -2;
    if (v == JS_UNDEF) return def;
    jsstr *s = js_tostr(v);
    if (!s) return -2;
    int idx = 0;
    const char *p = vals;
    while (*p) {
        const char *e = strchr(p, '|');
        int len = e ? (int)(e - p) : (int)strlen(p);
        if ((int)s->len == len && !memcmp(s->d, p, (usize)len)) return idx;
        idx++;
        if (!e) break;
        p = e + 1;
    }
    js_throw_err(E_RANGE, "Valor inválido para a opção %s: %s", name, s->d);
    return -1;
}

static int opt_bool(jsv opts, const char *name, int def) {   /* -1 se undefined e def < 0 */
    if (!jv_isobj(opts)) return def;
    jsv v = js_getn(opts, name);
    if (v == JS_EXC) return -2;
    if (v == JS_UNDEF) return def;
    return js_truthy(v) ? 1 : 0;
}

/* GetNumberOption: -1 se undefined; RangeError fora de [lo, hi] */
static int opt_num(jsv opts, const char *name, int lo, int hi, bool *exc) {
    *exc = false;
    if (!jv_isobj(opts)) return -1;
    jsv v = js_getn(opts, name);
    if (v == JS_EXC) { *exc = true; return -1; }
    if (v == JS_UNDEF) return -1;
    double d = js_tonum(v);
    if (js_pending()) { *exc = true; return -1; }
    if (d != d || d < lo || d > hi) { js_throw_err(E_RANGE, "%s fora do intervalo", name); *exc = true; return -1; }
    return (int)m_floor(d);
}

static int opt_str(jsv opts, const char *name, char *out, int cap) {   /* 1 lido, 0 ausente, -1 exceção */
    out[0] = 0;
    if (!jv_isobj(opts)) return 0;
    jsv v = js_getn(opts, name);
    if (v == JS_EXC) return -1;
    if (v == JS_UNDEF) return 0;
    jsstr *s = js_tostr(v);
    if (!s) return -1;
    snprintf(out, cap, "%s", s->d);
    return 1;
}

/* opções: undefined → objeto vazio; null → TypeError (ToObject) */
static jsv coerce_opts(jsv o) {
    if (o == JS_UNDEF) return jv_obj(js_newobj(NULL));
    if (o == JS_NULL) return js_throw_err(E_TYPE, "Não é possível converter null em objeto");
    return js_toobj(o);
}

/* ============================================================ partes (formatToParts) */
typedef struct { const char *type; int off, len; } part_t;
typedef struct { sbuf_t sb; part_t p[96]; int n; } parts_t;

static void pp(parts_t *P, const char *type, const char *s, int len) {
    if (len <= 0) return;
    if (P->n && !strcmp(type, "literal") && !strcmp(P->p[P->n - 1].type, "literal")) {
        sb_putn(&P->sb, s, len);
        P->p[P->n - 1].len += len;
        return;
    }
    if (P->n >= 96) { sb_putn(&P->sb, s, len); P->p[P->n - 1].len += len; return; }
    P->p[P->n].type = type;
    P->p[P->n].off = P->sb.len;
    P->p[P->n].len = len;
    P->n++;
    sb_putn(&P->sb, s, len);
}
static void pps(parts_t *P, const char *type, const char *s) { pp(P, type, s, (int)strlen(s)); }

static jsv parts_string(parts_t *P) {
    jsstr *s = js_strn(P->sb.p ? P->sb.p : "", P->sb.len);
    sb_free(&P->sb);
    return jv_str(s);
}

static jsv parts_array(parts_t *P, const char *extra_key, const char *extra_val) {
    jsobj *a = js_newarr(0);
    for (int i = 0; i < P->n; i++) {
        jsobj *o = js_newobj(J.realm->p_object);
        js_defn(o, "type", jv_str(js_strz(P->p[i].type)), 0);
        js_defn(o, "value", jv_str(js_strn(P->sb.p + P->p[i].off, P->p[i].len)), 0);
        if (extra_key) js_defn(o, extra_key, jv_str(js_strz(extra_val)), 0);
        js_arr_push(a, jv_obj(o));
    }
    sb_free(&P->sb);
    return jv_obj(a);
}

/* ============================================================ objetos com estado interno */
enum { K_NF = 1, K_DTF, K_COLL, K_PR, K_RTF, K_LF, K_LOC, K_SEG, K_DN };

static jsobj *intl_new(jsobj *proto, int kind, u32 size, void **st) {
    jsobj *buf = js_abuf_new(size + 8);
    if (!buf) return NULL;
    *(u32 *)buf->u.buf.data = (u32)kind;
    jsobj *o = js_newobj_cls(CL_INTL, proto);
    o->u.prim = jv_obj(buf);
    *st = buf->u.buf.data + 8;
    return o;
}

static void *intl_state(jsv v, int kind, const char *what) {
    if (jv_isobj(v) && jv_o(v)->cls == CL_INTL && jv_isobj(jv_o(v)->u.prim)) {
        jsobj *buf = jv_o(jv_o(v)->u.prim);
        if (buf->cls == CL_ARRAYBUFFER && buf->u.buf.data && *(u32 *)buf->u.buf.data == (u32)kind) return buf->u.buf.data + 8;
    }
    js_throw_err(E_TYPE, "%s chamado em objeto incompatível", what);
    return NULL;
}

/* ============================================================ regras de plural (CLDR) */
/* operandos: n valor absoluto, i parte inteira, v nº de dígitos da fração visível, f a fração como inteiro */
typedef struct { double n; double i; int v; double f; } plop_t;

static plop_t plop_from(const char *intd, const char *frac) {
    plop_t o = {0, 0, 0, 0};
    for (const char *p = intd; *p; p++) if (*p >= '0' && *p <= '9') o.i = o.i * 10 + (*p - '0');
    o.v = (int)strlen(frac);
    for (const char *p = frac; *p; p++) o.f = o.f * 10 + (*p - '0');
    o.n = o.i + (o.v ? o.f / m_pow(10, o.v) : 0);
    return o;
}

static plop_t plop_num(double x) {
    char b[64];
    if (x < 0) x = -x;
    js_numfmt(x, b, sizeof b);
    char *dot = strchr(b, '.');
    if (strchr(b, 'e')) { plop_t o = {x, m_floor(x), 0, 0}; return o; }
    if (dot) { *dot = 0; return plop_from(b, dot + 1); }
    return plop_from(b, "");
}

static const char *plural_cat(const loc_t *L, plop_t o, bool ordinal) {
    const char *g = L->lang;
    double i = o.i, n = o.n;
    if (ordinal) {
        if (!strcmp(g, "en")) {
            double m10 = m_fmod(n, 10), m100 = m_fmod(n, 100);
            if (m10 == 1 && m100 != 11) return "one";
            if (m10 == 2 && m100 != 12) return "two";
            if (m10 == 3 && m100 != 13) return "few";
            return "other";
        }
        if (!strcmp(g, "fr")) return n == 1 ? "one" : "other";
        if (!strcmp(g, "it")) return (n == 11 || n == 8 || n == 80 || n == 800) ? "many" : "other";
        return "other";
    }
    bool million = o.v == 0 && i != 0 && m_fmod(i, 1000000) == 0;
    if (!strcmp(g, "pt")) {
        if (!strcmp(L->region, "PT")) return (i == 1 && o.v == 0) ? "one" : million ? "many" : "other";
        return (i == 0 || i == 1) ? "one" : million ? "many" : "other";
    }
    if (!strcmp(g, "fr")) return (i == 0 || i == 1) ? "one" : million ? "many" : "other";
    if (!strcmp(g, "es")) return n == 1 ? "one" : million ? "many" : "other";
    if (!strcmp(g, "it")) return (i == 1 && o.v == 0) ? "one" : million ? "many" : "other";
    return (i == 1 && o.v == 0) ? "one" : "other";   /* en, de */
}

static const char *plural_cats(const loc_t *L, bool ordinal) {
    const char *g = L->lang;
    if (ordinal) return !strcmp(g, "en") ? "few,one,other,two" : !strcmp(g, "fr") ? "one,other" : !strcmp(g, "it") ? "many,other" : "other";
    if (!strcmp(g, "en") || !strcmp(g, "de")) return "one,other";
    return "many,one,other";
}

/* ============================================================ moedas e unidades */
typedef struct { const char *code; u8 digits; const char *sym_en, *sym_pt, *narrow, *en1, *enn, *pt1, *ptn; } cur_t;
static const cur_t CURS[] = {
    {"BRL", 2, "R$", "R$", "R$", "Brazilian real", "Brazilian reals", "Real brasileiro", "Reais brasileiros"},
    {"USD", 2, "$", "US$", "$", "US dollar", "US dollars", "Dólar americano", "Dólares americanos"},
    {"EUR", 2, "€", "€", "€", "euro", "euros", "Euro", "Euros"},
    {"GBP", 2, "£", "£", "£", "British pound", "British pounds", "Libra esterlina", "Libras esterlinas"},
    {"JPY", 0, "¥", "JP¥", "¥", "Japanese yen", "Japanese yen", "Iene japonês", "Ienes japoneses"},
    {"CAD", 2, "CA$", "CA$", "$", "Canadian dollar", "Canadian dollars", "Dólar canadense", "Dólares canadenses"},
    {"AUD", 2, "A$", "AU$", "$", "Australian dollar", "Australian dollars", "Dólar australiano", "Dólares australianos"},
    {"CNY", 2, "CN¥", "CN¥", "¥", "Chinese yuan", "Chinese yuan", "Yuan chinês", "Yuans chineses"},
    {"INR", 2, "₹", "₹", "₹", "Indian rupee", "Indian rupees", "Rupia indiana", "Rupias indianas"},
    {"MXN", 2, "MX$", "MX$", "$", "Mexican peso", "Mexican pesos", "Peso mexicano", "Pesos mexicanos"},
    {"ARS", 2, "ARS", "ARS", "$", "Argentine peso", "Argentine pesos", "Peso argentino", "Pesos argentinos"},
    {"CLP", 0, "CLP", "CLP", "$", "Chilean peso", "Chilean pesos", "Peso chileno", "Pesos chilenos"},
    {"COP", 2, "COP", "COP", "$", "Colombian peso", "Colombian pesos", "Peso colombiano", "Pesos colombianos"},
    {"CHF", 2, "CHF", "CHF", "CHF", "Swiss franc", "Swiss francs", "Franco suíço", "Francos suíços"},
    {"KRW", 0, "₩", "₩", "₩", "South Korean won", "South Korean won", "Won sul-coreano", "Wons sul-coreanos"},
    {"PYG", 0, "PYG", "PYG", "₲", "Paraguayan guarani", "Paraguayan guaranis", "Guarani paraguaio", "Guaranis paraguaios"},
    {"UYU", 2, "UYU", "UYU", "$", "Uruguayan peso", "Uruguayan pesos", "Peso uruguaio", "Pesos uruguaios"},
    {"BHD", 3, "BHD", "BHD", "BHD", "Bahraini dinar", "Bahraini dinars", "Dinar bareinita", "Dinares bareinitas"},
    {"KWD", 3, "KWD", "KWD", "KWD", "Kuwaiti dinar", "Kuwaiti dinars", "Dinar kuwaitiano", "Dinares kuwaitianos"},
};

static const cur_t *cur_find(const char *code) {
    for (u32 i = 0; i < sizeof CURS / sizeof CURS[0]; i++) if (!strcmp(CURS[i].code, code)) return &CURS[i];
    return NULL;
}

static const char *cur_symbol(const loc_t *L, const char *code, int disp, bool plural_one) {
    const cur_t *c = cur_find(code);
    if (disp == 2 || !c) return disp == 1 && c ? c->narrow : code;
    if (disp == 1) return c->narrow;
    if (disp == 3) {
        if (!strcmp(L->lang, "pt")) return plural_one ? c->pt1 : c->ptn;
        if (!strcmp(L->lang, "en")) return plural_one ? c->en1 : c->enn;
        return code;
    }
    if (!strcmp(L->lang, "pt")) return c->sym_pt;
    if (!strcmp(L->lang, "en")) {
        if (!strcmp(L->region, "US") || strcmp(code, "USD")) return c->sym_en;
        return "US$";
    }
    if (!strcmp(code, "USD")) return !strcmp(L->lang, "fr") ? "$US" : !strcmp(L->lang, "es") ? "US$" : !strcmp(L->lang, "it") ? "USD" : "$";
    return c->sym_en;
}

typedef struct { const char *id, *s, *nw, *en1, *enn, *pt1, *ptn; } unit_t;
static const unit_t UNITS[] = {
    {"acre", "ac", "ac", "acre", "acres", "acre", "acres"},
    {"bit", "bit", "bit", "bit", "bits", "bit", "bits"},
    {"byte", "byte", "B", "byte", "bytes", "byte", "bytes"},
    {"celsius", "°C", "°C", "degree Celsius", "degrees Celsius", "grau Celsius", "graus Celsius"},
    {"centimeter", "cm", "cm", "centimeter", "centimeters", "centímetro", "centímetros"},
    {"day", "day", "d", "day", "days", "dia", "dias"},
    {"degree", "deg", "°", "degree", "degrees", "grau", "graus"},
    {"fahrenheit", "°F", "°", "degree Fahrenheit", "degrees Fahrenheit", "grau Fahrenheit", "graus Fahrenheit"},
    {"fluid-ounce", "fl oz", "fl oz", "fluid ounce", "fluid ounces", "onça fluida", "onças fluidas"},
    {"foot", "ft", "′", "foot", "feet", "pé", "pés"},
    {"gallon", "gal", "gal", "gallon", "gallons", "galão", "galões"},
    {"gigabit", "Gb", "Gb", "gigabit", "gigabits", "gigabit", "gigabits"},
    {"gigabyte", "GB", "GB", "gigabyte", "gigabytes", "gigabyte", "gigabytes"},
    {"gram", "g", "g", "gram", "grams", "grama", "gramas"},
    {"hectare", "ha", "ha", "hectare", "hectares", "hectare", "hectares"},
    {"hour", "hr", "h", "hour", "hours", "hora", "horas"},
    {"inch", "in", "″", "inch", "inches", "polegada", "polegadas"},
    {"kilobit", "kb", "kb", "kilobit", "kilobits", "kilobit", "kilobits"},
    {"kilobyte", "kB", "kB", "kilobyte", "kilobytes", "kilobyte", "kilobytes"},
    {"kilogram", "kg", "kg", "kilogram", "kilograms", "quilograma", "quilogramas"},
    {"kilometer", "km", "km", "kilometer", "kilometers", "quilômetro", "quilômetros"},
    {"liter", "L", "L", "liter", "liters", "litro", "litros"},
    {"megabit", "Mb", "Mb", "megabit", "megabits", "megabit", "megabits"},
    {"megabyte", "MB", "MB", "megabyte", "megabytes", "megabyte", "megabytes"},
    {"meter", "m", "m", "meter", "meters", "metro", "metros"},
    {"microsecond", "μs", "μs", "microsecond", "microseconds", "microssegundo", "microssegundos"},
    {"mile", "mi", "mi", "mile", "miles", "milha", "milhas"},
    {"mile-scandinavian", "smi", "smi", "mile-scandinavian", "miles-scandinavian", "milha escandinava", "milhas escandinavas"},
    {"milliliter", "mL", "mL", "milliliter", "milliliters", "mililitro", "mililitros"},
    {"millimeter", "mm", "mm", "millimeter", "millimeters", "milímetro", "milímetros"},
    {"millisecond", "ms", "ms", "millisecond", "milliseconds", "milissegundo", "milissegundos"},
    {"minute", "min", "m", "minute", "minutes", "minuto", "minutos"},
    {"month", "mth", "m", "month", "months", "mês", "meses"},
    {"nanosecond", "ns", "ns", "nanosecond", "nanoseconds", "nanossegundo", "nanossegundos"},
    {"ounce", "oz", "oz", "ounce", "ounces", "onça", "onças"},
    {"percent", "%", "%", "percent", "percent", "por cento", "por cento"},
    {"petabyte", "PB", "PB", "petabyte", "petabytes", "petabyte", "petabytes"},
    {"pound", "lb", "lb", "pound", "pounds", "libra", "libras"},
    {"second", "sec", "s", "second", "seconds", "segundo", "segundos"},
    {"stone", "st", "st", "stone", "stones", "stone", "stones"},
    {"terabit", "Tb", "Tb", "terabit", "terabits", "terabit", "terabits"},
    {"terabyte", "TB", "TB", "terabyte", "terabytes", "terabyte", "terabytes"},
    {"week", "wk", "w", "week", "weeks", "semana", "semanas"},
    {"yard", "yd", "yd", "yard", "yards", "jarda", "jardas"},
    {"year", "yr", "y", "year", "years", "ano", "anos"},
};

static const unit_t *unit_find(const char *id, int len) {
    for (u32 i = 0; i < sizeof UNITS / sizeof UNITS[0]; i++)
        if ((int)strlen(UNITS[i].id) == len && !memcmp(UNITS[i].id, id, (usize)len)) return &UNITS[i];
    return NULL;
}

/* IsWellFormedUnitIdentifier: unidade sancionada, ou duas unidas por "-per-" */
static bool unit_ok(const char *u) {
    const char *per = strstr(u, "-per-");
    if (!per) return unit_find(u, (int)strlen(u)) != NULL;
    return unit_find(u, (int)(per - u)) && unit_find(per + 5, (int)strlen(per + 5)) && !strstr(per + 5, "-per-");
}

static bool cur_ok(const char *c) {
    if (strlen(c) != 3) return false;
    for (int i = 0; i < 3; i++) if (!is_alpha(c[i])) return false;
    return true;
}

/* ============================================================ NumberFormat */
enum { RM_HALFEXPAND, RM_CEIL, RM_FLOOR, RM_EXPAND, RM_TRUNC, RM_HALFCEIL, RM_HALFFLOOR, RM_HALFTRUNC, RM_HALFEVEN };
enum { RT_FRAC, RT_SIG, RT_MORE, RT_LESS };

typedef struct {
    const loc_t *L;
    char locale[48];
    u8 style;          /* 0 decimal 1 percent 2 currency 3 unit */
    char currency[4];
    u8 cdisp;          /* 0 symbol 1 narrowSymbol 2 code 3 name */
    u8 csign;          /* 0 standard 1 accounting */
    char unit[64];
    u8 udisp;          /* 0 short 1 narrow 2 long */
    u8 notation;       /* 0 standard 1 scientific 2 engineering 3 compact */
    u8 cdisplay;       /* 0 short 1 long */
    u8 grouping;       /* 0 false 1 always 2 auto 3 min2 */
    u8 sign;           /* 0 auto 1 never 2 always 3 exceptZero 4 negative */
    u8 rtype, rmode, tzd, rprio;
    int minInt, minFD, maxFD, minSD, maxSD, rinc;
} nf_t;

static const char *const RM_NAMES = "ceil|floor|expand|trunc|halfCeil|halfFloor|halfExpand|halfTrunc|halfEven";
static const u8 RM_MAP[] = {RM_CEIL, RM_FLOOR, RM_EXPAND, RM_TRUNC, RM_HALFCEIL, RM_HALFFLOOR, RM_HALFEXPAND, RM_HALFTRUNC, RM_HALFEVEN};
static const char *rm_name(int m) {
    static const char *n[] = {"halfExpand", "ceil", "floor", "expand", "trunc", "halfCeil", "halfFloor", "halfTrunc", "halfEven"};
    return n[m];
}

/* expansão decimal de |x|: dígitos significativos em d (sem zeros à esquerda), x = 0.d × 10^e */
typedef struct { char d[96]; int n, e; } dnum_t;

static void dnum_from(double x, dnum_t *r) {
    if (x < 0) x = -x;
    r->n = 0; r->e = 0;
    if (x == 0) return;
    /* os dígitos da representação mais curta que volta ao mesmo double (Number::toString), como no V8 e no
     * SpiderMonkey: 1.005 arredonda para 1.01, não pelo valor binário exato 1.00499... */
    char b[64];
    js_numfmt(x, b, sizeof b);
    int k = 0, point = -1, ex = 0;
    const char *p = b;
    for (; *p && *p != 'e'; p++) {
        if (*p == '.') { point = k; continue; }
        if (*p >= '0' && *p <= '9' && k < 95) r->d[k++] = *p;
    }
    if (point < 0) point = k;
    if (*p == 'e') { p++; bool neg = *p == '-'; if (*p == '-' || *p == '+') p++; while (*p >= '0' && *p <= '9') ex = ex * 10 + (*p++ - '0'); if (neg) ex = -ex; }
    int lead = 0;
    while (lead < k - 1 && r->d[lead] == '0') lead++;
    memmove(r->d, r->d + lead, (usize)(k - lead));
    k -= lead;
    point -= lead;
    while (k > 1 && r->d[k - 1] == '0') k--;
    r->n = k;
    r->e = point + ex;
    r->d[k] = 0;
}

/* dígito na posição de 10^p (0 se fora) */
static int dnum_at(const dnum_t *r, int p) {
    int idx = r->e - 1 - p;
    return idx >= 0 && idx < r->n ? r->d[idx] - '0' : 0;
}

/* arredonda mantendo a casa 10^p (p = -maxFD, ou e - maxSD); neg para os modos que olham o sinal */
static void dnum_round(dnum_t *r, int p, int mode, bool neg) {
    if (!r->n) return;
    int keep = r->e - p;                    /* dígitos significativos mantidos */
    if (keep >= r->n) return;
    bool any_rest = false, half_more = false, exact_half = false;
    int first = keep >= 0 ? r->d[keep] - '0' : 0;
    if (keep < 0) {
        any_rest = true;
        first = 0;                          /* o primeiro dígito descartado é um 0 implícito */
    } else {
        any_rest = true;
        bool tail = false;
        for (int i = keep + 1; i < r->n; i++) if (r->d[i] != '0') tail = true;
        half_more = first > 5 || (first == 5 && tail);
        exact_half = first == 5 && !tail;
    }
    bool up;
    int last = keep > 0 ? r->d[keep - 1] - '0' : 0;
    switch (mode) {
    case RM_CEIL: up = !neg && any_rest; break;
    case RM_FLOOR: up = neg && any_rest; break;
    case RM_EXPAND: up = any_rest; break;
    case RM_TRUNC: up = false; break;
    case RM_HALFCEIL: up = half_more || (exact_half && !neg); break;
    case RM_HALFFLOOR: up = half_more || (exact_half && neg); break;
    case RM_HALFTRUNC: up = half_more; break;
    case RM_HALFEVEN: up = half_more || (exact_half && (last & 1)); break;
    default: up = half_more || exact_half; break;
    }
    if (keep <= 0) {
        if (up) { r->d[0] = '1'; r->n = 1; r->e = p + 1; r->d[1] = 0; }
        else { r->n = 0; r->e = 0; }
        return;
    }
    r->n = keep;
    if (up) {
        int i = keep - 1;
        while (i >= 0 && r->d[i] == '9') { r->d[i] = '0'; i--; }
        if (i < 0) { memmove(r->d + 1, r->d, (usize)r->n); r->d[0] = '1'; r->n++; r->e++; }
        else r->d[i]++;
    }
    while (r->n > 1 && r->d[r->n - 1] == '0') r->n--;
    if (r->n == 1 && r->d[0] == '0') { r->n = 0; r->e = 0; }
    r->d[r->n] = 0;
}

static int dnum_mag(const dnum_t *r) { return r->n ? r->e - 1 : 0; }   /* expoente do dígito mais alto */

/* FormatNumericToString: dígitos inteiros e de fração já com mínimos e máximos aplicados */
static void nf_digits(const nf_t *F, double x, bool neg, char *ip, char *fp, int *mag_out) {
    dnum_t r;
    dnum_from(x, &r);
    int rt = F->rtype;
    dnum_t a = r, b = r;
    int minf = F->minFD;
    if (rt == RT_FRAC) {
        dnum_round(&a, -F->maxFD, F->rmode, neg);
    } else if (rt == RT_SIG) {
        dnum_round(&a, r.n ? r.e - F->maxSD : 0, F->rmode, neg);
        if (a.n && a.e != r.e && 0) {}
        minf = 0;
    } else {
        dnum_round(&a, -F->maxFD, F->rmode, neg);
        dnum_round(&b, r.n ? r.e - F->maxSD : 0, F->rmode, neg);
        int ma = -F->maxFD, mb = r.n ? r.e - F->maxSD : 0;
        bool pick_sig = rt == RT_MORE ? mb < ma : mb > ma;
        if (pick_sig) { a = b; rt = RT_SIG; minf = 0; } else rt = RT_FRAC;
    }
    *mag_out = dnum_mag(&a);
    /* parte inteira */
    int k = 0;
    if (a.e > 0) for (int p = a.e - 1; p >= 0 && k < 300; p--) ip[k++] = (char)('0' + dnum_at(&a, p));
    ip[k] = 0;
    if (!k) { ip[0] = '0'; ip[1] = 0; k = 1; }
    int ilen = (int)strlen(ip);
    if (ilen < F->minInt) {
        int pad = F->minInt - ilen;
        if (!strcmp(ip, "0")) ilen = 0, ip[0] = 0, pad = F->minInt;
        memmove(ip + pad, ip, (usize)ilen + 1);
        memset(ip, '0', (usize)pad);
    }
    /* fração */
    int fk = 0;
    int lowest = a.n ? a.e - a.n : 0;      /* expoente do último dígito significativo */
    int nfrac = lowest < 0 ? -lowest : 0;
    for (int p = -1; p >= -nfrac && fk < 120; p--) fp[fk++] = (char)('0' + dnum_at(&a, p));
    fp[fk] = 0;
    if (rt == RT_SIG) {
        /* zeros à direita até o mínimo de significativos */
        int sig = a.n;
        int need = F->minSD - (sig ? sig : 1);
        if (!a.n) need = F->minSD - 1;
        while (need-- > 0 && fk < 120) {
            if (a.n && a.e - fk > 0 && a.e > (int)strlen(ip) - 0 && 0) break;
            fp[fk++] = '0';
        }
        fp[fk] = 0;
        /* quando o inteiro já cobre os significativos pedidos, sem fração extra */
        int intsig = !strcmp(ip, "0") ? 0 : (int)strlen(ip);
        int have = intsig + (int)strlen(fp);
        if (intsig && have > F->minSD && (int)strlen(fp) > nfrac) {
            int keepf = F->minSD - intsig;
            if (keepf < nfrac) keepf = nfrac;
            if (keepf < 0) keepf = 0;
            fp[keepf] = 0;
        }
    } else {
        while (fk < minf && fk < 120) fp[fk++] = '0';
        fp[fk] = 0;
    }
    if (F->tzd == 1) {   /* stripIfInteger */
        bool allz = true;
        for (char *q = fp; *q; q++) if (*q != '0') allz = false;
        if (allz) fp[0] = 0;
    }
}

static void put_grouped(parts_t *P, const nf_t *F, const char *ip) {
    int n = (int)strlen(ip);
    int ming = F->grouping == 1 ? 1 : F->grouping == 3 ? 2 : F->L->mingrp;
    bool group = F->grouping != 0 && n >= 4 + (ming - 1);
    if (!group) { pp(P, "integer", ip, n); return; }
    int first = n % 3 ? n % 3 : 3;
    pp(P, "integer", ip, first);
    for (int i = first; i < n; i += 3) {
        pps(P, "group", F->L->grp);
        pp(P, "integer", ip + i, 3);
    }
}

typedef struct { int pow; const char *s_en, *s_pt, *s_es, *s_fr, *s_de, *s_it; const char *l_en, *l_pt1, *l_ptn; } compact_t;
static const compact_t COMPACT[] = {
    {3, "K", NBSP "mil", NBSP "mil", NBSP "k", NULL, NULL, " thousand", " mil", " mil"},
    {6, "M", NBSP "mi", NBSP "M", NBSP "M", NBSP "Mio.", NBSP "Mln", " million", " milhão", " milhões"},
    {9, "B", NBSP "bi", NBSP "mil" NBSP "M", NBSP "Md", NBSP "Mrd.", NBSP "Mrd", " billion", " bilhão", " bilhões"},
    {12, "T", NBSP "tri", NBSP "B", NBSP "Bn", NBSP "Bio.", NBSP "Bln", " trillion", " trilhão", " trilhões"},
};

static const char *compact_suffix(const nf_t *F, int pw, bool one) {
    for (int i = 0; i < 4; i++) {
        if (COMPACT[i].pow != pw) continue;
        const compact_t *c = &COMPACT[i];
        const char *g = F->L->lang;
        if (F->cdisplay == 1) {
            if (!strcmp(g, "en")) return c->l_en;
            if (!strcmp(g, "pt")) return one ? c->l_pt1 : c->l_ptn;
        }
        if (!strcmp(g, "en")) return c->s_en;
        if (!strcmp(g, "pt")) return c->s_pt;
        if (!strcmp(g, "es")) return c->s_es;
        if (!strcmp(g, "fr")) return c->s_fr;
        if (!strcmp(g, "de")) return c->s_de;
        if (!strcmp(g, "it")) return c->s_it;
        return c->s_en;
    }
    return NULL;
}

/* a parte numérica (sem sinal nem moeda) */
static void nf_body(parts_t *P, const nf_t *F, double x, bool neg, char *ipo, char *fpo) {
    char ip[340], fp[130];
    int mag = 0;
    if (x != x) { pps(P, "nan", "NaN"); strcpy(ipo, "0"); fpo[0] = 0; return; }
    if (!m_isfinite(x)) { pps(P, "infinity", "∞"); strcpy(ipo, "0"); fpo[0] = 0; return; }
    if (F->style == 1) x *= 100;
    if (F->notation == 3) {
        dnum_t r;
        dnum_from(x, &r);
        int m = dnum_mag(&r);
        int pw = m >= 3 ? (m >= 15 ? 12 : m / 3 * 3) : 0;
        for (int tries = 0; tries < 2; tries++) {
            const char *suf = pw ? compact_suffix(F, pw, false) : NULL;
            double sv = suf ? x / m_pow(10, pw) : x;
            nf_digits(F, sv, neg, ip, fp, &mag);
            if (suf && mag >= 3 && pw < 12) { pw += 3; continue; }
            if (!suf && pw == 0 && mag >= 3 && tries == 0) { pw = 3; if (compact_suffix(F, 3, false)) continue; }
            if (!suf) pw = 0;
            break;
        }
        const char *suf = pw ? compact_suffix(F, pw, false) : NULL;
        put_grouped(P, F, ip);
        if (fp[0]) { pps(P, "decimal", F->L->dec); pps(P, "fraction", fp); }
        if (suf) {
            plop_t o = plop_from(ip, fp);
            suf = compact_suffix(F, pw, !strcmp(plural_cat(F->L, o, false), "one"));
            if (!strncmp(suf, NBSP, 2)) { pp(P, "literal", suf, 2); pps(P, "compact", suf + 2); }
            else if (suf[0] == ' ') { pp(P, "literal", " ", 1); pps(P, "compact", suf + 1); }
            else pps(P, "compact", suf);
        }
        strcpy(ipo, ip); strcpy(fpo, fp);
        return;
    }
    if (F->notation == 1 || F->notation == 2) {
        dnum_t r;
        dnum_from(x, &r);
        int e = r.n ? r.e - 1 : 0;
        if (F->notation == 2) e = (int)(m_floor((double)e / 3) * 3);
        double mant = r.n ? x / m_pow(10, e) : 0;
        nf_digits(F, mant, neg, ip, fp, &mag);
        if (mag >= (F->notation == 2 ? 3 : 1)) { e += F->notation == 2 ? 3 : 1; nf_digits(F, x / m_pow(10, e), neg, ip, fp, &mag); }
        pps(P, "integer", ip);
        if (fp[0]) { pps(P, "decimal", F->L->dec); pps(P, "fraction", fp); }
        pps(P, "exponentSeparator", "E");
        if (e < 0) { pps(P, "exponentMinusSign", "-"); e = -e; }
        char eb[12];
        snprintf(eb, sizeof eb, "%d", e);
        pps(P, "exponentInteger", eb);
        strcpy(ipo, ip); strcpy(fpo, fp);
        return;
    }
    nf_digits(F, x, neg, ip, fp, &mag);
    put_grouped(P, F, ip);
    if (fp[0]) { pps(P, "decimal", F->L->dec); pps(P, "fraction", fp); }
    strcpy(ipo, ip); strcpy(fpo, fp);
}

static bool all_zero(const char *ip, const char *fp) {
    for (const char *q = ip; *q; q++) if (*q != '0') return false;
    for (const char *q = fp; *q; q++) if (*q != '0') return false;
    return true;
}

static void nf_unit_word(parts_t *P, const nf_t *F, plop_t o, bool *space_before) {
    const char *u = F->unit;
    const char *per = strstr(u, "-per-");
    int ulen = per ? (int)(per - u) : (int)strlen(u);
    const unit_t *a = unit_find(u, ulen), *b = per ? unit_find(per + 5, (int)strlen(per + 5)) : NULL;
    if (!a) { pps(P, "unit", u); return; }
    bool one = !strcmp(plural_cat(F->L, o, false), "one");
    bool pt = !strcmp(F->L->lang, "pt");
    const char *w;
    if (F->udisp == 2) w = pt ? (one ? a->pt1 : a->ptn) : (one ? a->en1 : a->enn);
    else w = F->udisp == 1 ? a->nw : a->s;
    if (F->udisp == 0 && !strcmp(a->id, "day")) w = pt ? (one ? "dia" : "dias") : (one ? "day" : "days");
    if (F->udisp == 0 && !strcmp(a->id, "year")) w = pt ? (one ? "ano" : "anos") : (one ? "yr" : "yrs");
    if (F->udisp == 0 && !strcmp(a->id, "week")) w = pt ? (one ? "sem." : "sem.") : (one ? "wk" : "wks");
    if (F->udisp == 0 && !strcmp(a->id, "month")) w = pt ? (one ? "mês" : "meses") : (one ? "mth" : "mths");
    if (F->udisp == 0 && !strcmp(a->id, "hour") && pt) w = "h";
    if (F->udisp == 0 && !strcmp(a->id, "second") && pt) w = "seg";
    *space_before = !(F->udisp == 1 || !strcmp(a->id, "percent") || (w[0] == '\xC2' && w[1] == '\xB0') || !strcmp(w, "′") || !strcmp(w, "″"));
    if (!strcmp(a->id, "percent") && F->udisp != 2 && *F->L->pct) *space_before = true;
    if (b) {
        sbuf_t sb = {0};
        if (F->udisp == 2) sb_printf(&sb, "%s %s %s", w, pt ? "por" : "per", pt ? b->pt1 : b->en1);
        else sb_printf(&sb, "%s/%s", w, F->udisp == 1 ? b->nw : b->s);
        pp(P, "unit", sb.p, sb.len);
        sb_free(&sb);
        return;
    }
    pps(P, "unit", w);
}

/* PartitionNumberPattern */
static void nf_partition(parts_t *P, const nf_t *F, double x) {
    bool neg = x < 0 || (x == 0 && 1 / x < 0);
    double ax = neg ? -x : x;
    parts_t body = {0};
    char ip[340], fp[130];
    nf_body(&body, F, ax, neg, ip, fp);
    bool zero = x == x && all_zero(ip, fp);
    /* sinal (signDisplay) */
    const char *sg = NULL;
    switch (F->sign) {
    case 1: break;
    case 2: sg = neg ? "-" : "+"; break;
    case 3: if (!zero && x == x) sg = neg ? "-" : "+"; break;
    case 4: if (neg && !zero) sg = "-"; break;
    default: if (neg && (!zero || x != x || 1)) sg = neg ? "-" : NULL; if (neg && zero && x == x) sg = "-"; break;
    }
    if (F->sign == 0 && neg && x == 0) sg = "-";
    bool accounting = F->style == 2 && F->csign == 1 && sg && sg[0] == '-';
    const char *sgtype = sg ? (sg[0] == '-' ? "minusSign" : "plusSign") : NULL;
    /* moeda */
    const char *cur = NULL;
    int cpos = F->L->cur_pos;
    if (F->style == 2) {
        plop_t o = plop_from(ip, fp);
        cur = cur_symbol(F->L, F->currency, F->cdisp, !strcmp(plural_cat(F->L, o, false), "one"));
        if (F->cdisp == 3) cpos = 3;   /* nome por extenso sempre depois */
    }
    bool cur_alpha = cur && is_alpha(cur[strlen(cur) - 1]);
    if (accounting) { pps(P, "literal", "("); sg = NULL; }
    if (F->style == 2 && cpos != 3 && cpos != 2) {
        if (sg) pps(P, sgtype, sg);
        pps(P, "currency", cur);
        if (cpos == 1 || cur_alpha) pps(P, "literal", NBSP);
    } else if (sg) pps(P, sgtype, sg);
    for (int i = 0; i < body.n; i++) pp(P, body.p[i].type, body.sb.p + body.p[i].off, body.p[i].len);
    sb_free(&body.sb);
    if (F->style == 1) { if (*F->L->pct) pps(P, "literal", F->L->pct); pps(P, "percentSign", "%"); }
    if (F->style == 2 && (cpos == 2 || cpos == 3)) { pps(P, "literal", cpos == 3 ? " " : NBSP); pps(P, "currency", cur); }
    if (F->style == 3) {
        plop_t o = plop_from(ip, fp);
        parts_t u = {0};
        bool sp = true;
        nf_unit_word(&u, F, o, &sp);
        if (sp) pps(P, "literal", F->udisp == 0 && strcmp(F->unit, "percent") ? " " : (*F->L->pct && !strcmp(F->unit, "percent") ? F->L->pct : " "));
        for (int i = 0; i < u.n; i++) pp(P, u.p[i].type, u.sb.p + u.p[i].off, u.p[i].len);
        sb_free(&u.sb);
    }
    if (accounting) pps(P, "literal", ")");
}

/* valor a formatar: Number, BigInt (como texto decimal exato) ou string numérica */
static int nf_value(jsv v, double *out) {
    if (jv_isobj(v)) { v = js_toprim(v, 1); if (v == JS_EXC) return -1; }
    if (jv_isbig(v)) { jsstr *s = js_tostr(v); if (!s) return -1; *out = js_str_to_number(s); return 0; }
    *out = js_tonum(v);
    return js_pending() ? -1 : 0;
}

static jsobj *nf_proto;

static int nf_setup(nf_t *F, jsv locales, jsv opts_in) {
    memset(F, 0, sizeof *F);
    if (resolve_locale(locales, F->locale, sizeof F->locale, &F->L) < 0) return -1;
    jsv opts = coerce_opts(opts_in);
    if (opts == JS_EXC) return -1;
    int r;
    if ((r = opt_enum(opts, "localeMatcher", "lookup|best fit", 1)) < 0) return -1;
    char nu[16];
    if (opt_str(opts, "numberingSystem", nu, sizeof nu) < 0) return -1;
    if ((r = opt_enum(opts, "style", "decimal|percent|currency|unit", 0)) < 0) return -1;
    F->style = (u8)r;
    char cur[16];
    int hc = opt_str(opts, "currency", cur, sizeof cur);
    if (hc < 0) return -1;
    if (hc && !cur_ok(cur)) { js_throw_err(E_RANGE, "Código de moeda inválido: %s", cur); return -1; }
    if ((r = opt_enum(opts, "currencyDisplay", "symbol|narrowSymbol|code|name", 0)) < 0) return -1;
    F->cdisp = (u8)r;
    if ((r = opt_enum(opts, "currencySign", "standard|accounting", 0)) < 0) return -1;
    F->csign = (u8)r;
    int hu = opt_str(opts, "unit", F->unit, sizeof F->unit);
    if (hu < 0) return -1;
    if (hu && !unit_ok(F->unit)) { js_throw_err(E_RANGE, "Unidade inválida: %s", F->unit); return -1; }
    if ((r = opt_enum(opts, "unitDisplay", "short|narrow|long", 0)) < 0) return -1;
    F->udisp = (u8)r;
    if (F->style == 2) {
        if (!hc) { js_throw_err(E_TYPE, "A opção currency é obrigatória com style \"currency\""); return -1; }
        for (int i = 0; i < 3; i++) F->currency[i] = upc(cur[i]);
    }
    if (F->style == 3 && !hu) { js_throw_err(E_TYPE, "A opção unit é obrigatória com style \"unit\""); return -1; }
    if ((r = opt_enum(opts, "notation", "standard|scientific|engineering|compact", 0)) < 0) return -1;
    F->notation = (u8)r;
    /* SetNumberFormatDigitOptions */
    int cdig = 2;
    if (F->style == 2) { const cur_t *c = cur_find(F->currency); cdig = c ? c->digits : 2; }
    int mnfdD = 0, mxfdD = 3;
    if (F->style == 2 && F->notation == 0) mnfdD = mxfdD = cdig;
    else if (F->style == 1) mxfdD = 0;
    bool ex;
    int mnid = opt_num(opts, "minimumIntegerDigits", 1, 21, &ex); if (ex) return -1;
    int mnfd = opt_num(opts, "minimumFractionDigits", 0, 100, &ex); if (ex) return -1;
    int mxfd = opt_num(opts, "maximumFractionDigits", 0, 100, &ex); if (ex) return -1;
    int mnsd = opt_num(opts, "minimumSignificantDigits", 1, 21, &ex); if (ex) return -1;
    int mxsd = opt_num(opts, "maximumSignificantDigits", 1, 21, &ex); if (ex) return -1;
    F->rinc = opt_num(opts, "roundingIncrement", 1, 5000, &ex); if (ex) return -1;
    if (F->rinc < 0) F->rinc = 1;
    if ((r = opt_enum(opts, "roundingMode", RM_NAMES, 6)) < 0) return -1;
    F->rmode = RM_MAP[r];
    if ((r = opt_enum(opts, "roundingPriority", "auto|morePrecision|lessPrecision", 0)) < 0) return -1;
    F->rprio = (u8)r;
    if ((r = opt_enum(opts, "trailingZeroDisplay", "auto|stripIfInteger", 0)) < 0) return -1;
    F->tzd = (u8)r;
    F->minInt = mnid < 0 ? 1 : mnid;
    bool hasSd = mnsd >= 0 || mxsd >= 0, hasFd = mnfd >= 0 || mxfd >= 0;
    bool needSd = true, needFd = true;
    if (F->rprio == 0) {
        needSd = hasSd;
        if (needSd || (!hasFd && F->notation == 3)) needFd = false;
    }
    if (needSd) {
        if (hasSd) {
            F->minSD = mnsd < 0 ? 1 : mnsd;
            F->maxSD = mxsd < 0 ? 21 : mxsd;
            if (F->minSD > F->maxSD) { js_throw_err(E_RANGE, "maximumSignificantDigits menor que o mínimo"); return -1; }
        } else { F->minSD = 1; F->maxSD = 21; }
    }
    if (needFd) {
        if (hasFd) {
            if (mnfd < 0) mnfd = mnfdD < mxfd ? mnfdD : mxfd;
            else if (mxfd < 0) mxfd = mxfdD > mnfd ? mxfdD : mnfd;
            else if (mnfd > mxfd) { js_throw_err(E_RANGE, "maximumFractionDigits menor que o mínimo"); return -1; }
            F->minFD = mnfd; F->maxFD = mxfd;
        } else { F->minFD = mnfdD; F->maxFD = mxfdD; }
    }
    if (!needSd && !needFd) { F->minFD = 0; F->maxFD = 0; F->minSD = 1; F->maxSD = 2; F->rtype = RT_MORE; }
    else if (F->rprio == 0) F->rtype = needSd ? RT_SIG : RT_FRAC;
    else F->rtype = F->rprio == 1 ? RT_MORE : RT_LESS;
    if ((r = opt_enum(opts, "compactDisplay", "short|long", 0)) < 0) return -1;
    F->cdisplay = (u8)r;
    /* useGrouping: booleano ou "min2"/"auto"/"always" */
    jsv ug = jv_isobj(opts) ? js_getn(opts, "useGrouping") : JS_UNDEF;
    if (ug == JS_EXC) return -1;
    if (ug == JS_UNDEF) F->grouping = F->notation == 3 ? 3 : 2;
    else if (ug == JS_TRUE) F->grouping = 1;
    else if (ug == JS_FALSE || ug == JS_NULL || (jv_isnum(ug) && jv_n(ug) == 0) || (jv_isstr(ug) && !jv_s(ug)->len)) F->grouping = 0;
    else {
        jsstr *s = js_tostr(ug);
        if (!s) return -1;
        if (!strcmp(s->d, "min2")) F->grouping = 3;
        else if (!strcmp(s->d, "auto")) F->grouping = 2;
        else if (!strcmp(s->d, "always")) F->grouping = 1;
        else if (!strcmp(s->d, "true") || !strcmp(s->d, "false")) F->grouping = F->notation == 3 ? 3 : 2;
        else { js_throw_err(E_RANGE, "Valor inválido para useGrouping: %s", s->d); return -1; }
    }
    if ((r = opt_enum(opts, "signDisplay", "auto|never|always|exceptZero|negative", 0)) < 0) return -1;
    F->sign = (u8)r;
    return 0;
}

static jsv nf_make(jsv locales, jsv opts) {
    nf_t *F;
    jsobj *o = intl_new(nf_proto, K_NF, sizeof(nf_t), (void **)&F);
    if (!o) return JS_EXC;
    nf_t tmp;
    if (nf_setup(&tmp, locales, opts) < 0) return JS_EXC;
    *F = tmp;
    return jv_obj(o);
}

NATIVE(nf_ctor) { UNUSED_ARGS; return nf_make(ARG(0), ARG(1)); }

static jsv nf_format_value(const nf_t *F, jsv v) {
    double x;
    if (nf_value(v, &x) < 0) return JS_EXC;
    parts_t P = {0};
    nf_partition(&P, F, x);
    return parts_string(&P);
}

NATIVE(nf_bound_format) {
    UNUSED_ARGS;
    nf_t *F = intl_state(self->u.nat.data, K_NF, "format");
    if (!F) return JS_EXC;
    return nf_format_value(F, ARG(0));
}

NATIVE(nf_format_get) {
    UNUSED_ARGS;
    if (!intl_state(thisv, K_NF, "Intl.NumberFormat.prototype.format")) return JS_EXC;
    jsobj *o = jv_o(thisv);
    jsprop *p = js_ownprop(o, A[A_name]) ? NULL : NULL;
    (void)p;
    jsobj *f = js_newnative(nf_bound_format, "", 1, 0);
    f->u.nat.data = thisv;
    return jv_obj(f);
}

NATIVE(nf_format_parts) {
    UNUSED_ARGS;
    nf_t *F = intl_state(thisv, K_NF, "Intl.NumberFormat.prototype.formatToParts");
    if (!F) return JS_EXC;
    double x;
    if (nf_value(ARG(0), &x) < 0) return JS_EXC;
    parts_t P = {0};
    nf_partition(&P, F, x);
    return parts_array(&P, NULL, NULL);
}

NATIVE(nf_format_range) {
    UNUSED_ARGS;
    nf_t *F = intl_state(thisv, K_NF, "Intl.NumberFormat.prototype.formatRange");
    if (!F) return JS_EXC;
    if (ARG(0) == JS_UNDEF || ARG(1) == JS_UNDEF) return js_throw_err(E_TYPE, "formatRange precisa de início e fim");
    double a, b;
    if (nf_value(ARG(0), &a) < 0 || nf_value(ARG(1), &b) < 0) return JS_EXC;
    if (a != a || b != b) return js_throw_err(E_RANGE, "formatRange com NaN");
    parts_t P = {0};
    nf_partition(&P, F, a);
    parts_t Q = {0};
    nf_partition(&Q, F, b);
    jsv sa = parts_string(&P), sbv = parts_string(&Q);
    if (!strcmp(jv_s(sa)->d, jv_s(sbv)->d)) return jv_str(js_str_fmt("~%s", jv_s(sa)->d));
    return jv_str(js_str_fmt("%s–%s", jv_s(sa)->d, jv_s(sbv)->d));
}

static void put_s(jsobj *o, const char *k, const char *v) { js_defn(o, k, jv_str(js_strz(v)), 0); }
static void put_n(jsobj *o, const char *k, int v) { js_defn(o, k, jv_int(v), 0); }

NATIVE(nf_resolved) {
    UNUSED_ARGS;
    nf_t *F = intl_state(thisv, K_NF, "Intl.NumberFormat.prototype.resolvedOptions");
    if (!F) return JS_EXC;
    jsobj *o = js_newobj(J.realm->p_object);
    static const char *styles[] = {"decimal", "percent", "currency", "unit"};
    static const char *cdisp[] = {"symbol", "narrowSymbol", "code", "name"};
    static const char *udisp[] = {"short", "narrow", "long"};
    static const char *nots[] = {"standard", "scientific", "engineering", "compact"};
    static const char *signs[] = {"auto", "never", "always", "exceptZero", "negative"};
    put_s(o, "locale", F->locale);
    put_s(o, "numberingSystem", "latn");
    put_s(o, "style", styles[F->style]);
    if (F->style == 2) { put_s(o, "currency", F->currency); put_s(o, "currencyDisplay", cdisp[F->cdisp]); put_s(o, "currencySign", F->csign ? "accounting" : "standard"); }
    if (F->style == 3) { put_s(o, "unit", F->unit); put_s(o, "unitDisplay", udisp[F->udisp]); }
    put_n(o, "minimumIntegerDigits", F->minInt);
    if (F->rtype != RT_SIG) { put_n(o, "minimumFractionDigits", F->minFD); put_n(o, "maximumFractionDigits", F->maxFD); }
    if (F->rtype != RT_FRAC) { put_n(o, "minimumSignificantDigits", F->minSD); put_n(o, "maximumSignificantDigits", F->maxSD); }
    if (F->grouping == 0) js_defn(o, "useGrouping", JS_FALSE, 0);
    else put_s(o, "useGrouping", F->grouping == 1 ? "always" : F->grouping == 3 ? "min2" : "auto");
    put_s(o, "notation", nots[F->notation]);
    if (F->notation == 3) put_s(o, "compactDisplay", F->cdisplay ? "long" : "short");
    put_s(o, "signDisplay", signs[F->sign]);
    put_n(o, "roundingIncrement", F->rinc ? F->rinc : 1);
    put_s(o, "roundingMode", rm_name(F->rmode));
    put_s(o, "roundingPriority", F->rtype == RT_MORE && F->rprio != 2 ? (F->rprio == 0 ? "morePrecision" : "morePrecision") : F->rtype == RT_LESS ? "lessPrecision" : "auto");
    if (F->rprio == 0 && F->rtype == RT_MORE) put_s(o, "roundingPriority", "morePrecision");
    put_s(o, "trailingZeroDisplay", F->tzd ? "stripIfInteger" : "auto");
    return jv_obj(o);
}

/* Number.prototype.toLocaleString */
NATIVE(num_tolocale) {
    UNUSED_ARGS;
    jsv v = thisv;
    if (jv_isobj(v) && jv_o(v)->cls == CL_NUMBER) v = jv_o(v)->u.prim;
    if (!jv_isnum(v)) return js_throw_err(E_TYPE, "Number.prototype.toLocaleString chamado em algo que não é número");
    nf_t F;
    if (nf_setup(&F, ARG(0), ARG(1)) < 0) return JS_EXC;
    return nf_format_value(&F, v);
}

/* ============================================================ fusos horários */
typedef struct { const char *name; i16 off; u8 rule; } tz_t;   /* off em minutos; rule 0 fixo, 1 EUA, 2 UE */
static const tz_t TZS[] = {
    {"UTC", 0, 0}, {"America/Sao_Paulo", -180, 0}, {"America/Fortaleza", -180, 0}, {"America/Recife", -180, 0},
    {"America/Bahia", -180, 0}, {"America/Belem", -180, 0}, {"America/Maceio", -180, 0}, {"America/Araguaina", -180, 0},
    {"America/Manaus", -240, 0}, {"America/Cuiaba", -240, 0}, {"America/Campo_Grande", -240, 0}, {"America/Porto_Velho", -240, 0},
    {"America/Boa_Vista", -240, 0}, {"America/Rio_Branco", -300, 0}, {"America/Noronha", -120, 0},
    {"America/Argentina/Buenos_Aires", -180, 0}, {"America/Buenos_Aires", -180, 0}, {"America/Montevideo", -180, 0},
    {"America/Santiago", -240, 0}, {"America/Bogota", -300, 0}, {"America/Lima", -300, 0}, {"America/Caracas", -240, 0},
    {"America/Asuncion", -180, 0}, {"America/La_Paz", -240, 0}, {"America/Mexico_City", -360, 0},
    {"America/New_York", -300, 1}, {"America/Toronto", -300, 1}, {"America/Detroit", -300, 1}, {"America/Chicago", -360, 1},
    {"America/Denver", -420, 1}, {"America/Phoenix", -420, 0}, {"America/Los_Angeles", -480, 1}, {"America/Vancouver", -480, 1},
    {"America/Anchorage", -540, 1}, {"Pacific/Honolulu", -600, 0},
    {"Europe/London", 0, 2}, {"Europe/Lisbon", 0, 2}, {"Europe/Dublin", 0, 2}, {"Atlantic/Azores", -60, 2},
    {"Europe/Madrid", 60, 2}, {"Europe/Paris", 60, 2}, {"Europe/Berlin", 60, 2}, {"Europe/Rome", 60, 2},
    {"Europe/Amsterdam", 60, 2}, {"Europe/Brussels", 60, 2}, {"Europe/Vienna", 60, 2}, {"Europe/Zurich", 60, 2},
    {"Europe/Stockholm", 60, 2}, {"Europe/Oslo", 60, 2}, {"Europe/Copenhagen", 60, 2}, {"Europe/Warsaw", 60, 2},
    {"Europe/Prague", 60, 2}, {"Europe/Athens", 120, 2}, {"Europe/Helsinki", 120, 2}, {"Europe/Kiev", 120, 2},
    {"Europe/Kyiv", 120, 2}, {"Europe/Moscow", 180, 0}, {"Europe/Istanbul", 180, 0},
    {"Africa/Lagos", 60, 0}, {"Africa/Johannesburg", 120, 0}, {"Africa/Cairo", 120, 0}, {"Africa/Luanda", 60, 0},
    {"Africa/Maputo", 120, 0}, {"Asia/Dubai", 240, 0}, {"Asia/Kolkata", 330, 0}, {"Asia/Calcutta", 330, 0},
    {"Asia/Shanghai", 480, 0}, {"Asia/Hong_Kong", 480, 0}, {"Asia/Singapore", 480, 0}, {"Asia/Tokyo", 540, 0},
    {"Asia/Seoul", 540, 0}, {"Australia/Perth", 480, 0}, {"Asia/Jakarta", 420, 0}, {"Asia/Bangkok", 420, 0},
};

static int ieq(const char *a, const char *b) {
    while (*a && *b) { if (lowc(*a) != lowc(*b)) return 0; a++; b++; }
    return *a == *b;
}

/* dia do mês do n-ésimo domingo (n = -1: último) de um mês (1..12) */
static double days_civil(int y, int m, int d);
static int nth_sunday(int y, int m, int n) {
    if (n > 0) {
        int wd = (int)m_fmod(days_civil(y, m, 1) + 4, 7);
        if (wd < 0) wd += 7;
        return 1 + (7 - wd) % 7 + (n - 1) * 7;
    }
    static const int ml[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int last = ml[m - 1] + (m == 2 && ((y % 4 == 0 && y % 100) || y % 400 == 0));
    int wd = (int)m_fmod(days_civil(y, m, last) + 4, 7);
    if (wd < 0) wd += 7;
    return last - wd;
}

/* diferença do fuso em minutos para o instante t (UTC, ms) */
static int tz_offset(const char *name, i16 fixed, double t) {
    const tz_t *z = NULL;
    for (u32 i = 0; i < sizeof TZS / sizeof TZS[0]; i++) if (!strcmp(TZS[i].name, name)) z = &TZS[i];
    if (!z) return fixed;
    if (!z->rule) return z->off;
    double day = m_floor(t / 86400000.0);
    int y, m, d;
    extern void js_intl_civil(double z, int *y, int *m, int *d);
    js_intl_civil(day, &y, &m, &d);
    double ms = t;
    if (z->rule == 1) {   /* 2º domingo de março 2:00 local até o 1º domingo de novembro 2:00 local */
        double a = days_civil(y, 3, nth_sunday(y, 3, 2)) * 86400000.0 + (2 * 60 - z->off) * 60000.0;
        double b = days_civil(y, 11, nth_sunday(y, 11, 1)) * 86400000.0 + (2 * 60 - z->off - 60) * 60000.0;
        return ms >= a && ms < b ? z->off + 60 : z->off;
    }
    double a = days_civil(y, 3, nth_sunday(y, 3, -1)) * 86400000.0 + 3600000.0;     /* último domingo de março 1:00 UTC */
    double b = days_civil(y, 10, nth_sunday(y, 10, -1)) * 86400000.0 + 3600000.0;   /* último domingo de outubro */
    return ms >= a && ms < b ? z->off + 60 : z->off;
}

/* nome canônico (IsValidTimeZoneName + CanonicalizeTimeZoneName) ou deslocamento ±HH:MM; false se inválido */
static bool tz_resolve(const char *in, char *out, int cap, i16 *fixed) {
    *fixed = 0;
    if (ieq(in, "UTC") || ieq(in, "Etc/UTC") || ieq(in, "GMT") || ieq(in, "Etc/GMT") || ieq(in, "Etc/Universal") ||
        ieq(in, "Etc/Zulu") || ieq(in, "Universal") || ieq(in, "Zulu") || ieq(in, "Etc/UCT") || ieq(in, "UCT")) {
        snprintf(out, cap, "UTC");
        return true;
    }
    if ((in[0] == '+' || in[0] == '-') && in[1] >= '0' && in[1] <= '9') {
        int h = 0, mi = 0, i = 1, k = 0;
        while (in[i] >= '0' && in[i] <= '9' && k < 2) { h = h * 10 + in[i++] - '0'; k++; }
        if (k != 2) return false;
        if (in[i] == ':') i++;
        k = 0;
        while (in[i] >= '0' && in[i] <= '9' && k < 2) { mi = mi * 10 + in[i++] - '0'; k++; }
        if (in[i] || (k != 0 && k != 2) || h > 23 || mi > 59) return false;
        *fixed = (i16)((in[0] == '-' ? -1 : 1) * (h * 60 + mi));
        snprintf(out, cap, "%c%02d:%02d", *fixed < 0 ? '-' : '+', h, mi);
        return true;
    }
    if (!strncmp(in, "Etc/GMT", 7) && (in[7] == '+' || in[7] == '-')) {   /* sinal invertido no padrão POSIX */
        int h = 0, i = 8;
        while (in[i] >= '0' && in[i] <= '9') h = h * 10 + in[i++] - '0';
        if (in[i] || h > 14 || i == 8) return false;
        *fixed = (i16)((in[7] == '-' ? 1 : -1) * h * 60);
        snprintf(out, cap, "Etc/GMT%c%d", in[7], h);
        return true;
    }
    for (u32 i = 0; i < sizeof TZS / sizeof TZS[0]; i++) {
        if (ieq(TZS[i].name, in)) {
            const char *n = TZS[i].name;
            if (!strcmp(n, "Asia/Calcutta")) n = "Asia/Kolkata";
            if (!strcmp(n, "America/Buenos_Aires")) n = "America/Argentina/Buenos_Aires";
            if (!strcmp(n, "Europe/Kyiv")) n = "Europe/Kiev";
            snprintf(out, cap, "%s", n);
            return true;
        }
    }
    return false;
}

/* ============================================================ datas: aritmética civil (proléptica gregoriana) */
static double days_civil(int y, int m, int d) {
    double yy = y - (m <= 2);
    double era = m_floor(yy / 400);
    double yoe = yy - era * 400;
    double doy = m_floor((153.0 * (m + (m > 2 ? -3 : 9)) + 2) / 5) + d - 1;
    double doe = yoe * 365 + m_floor(yoe / 4) - m_floor(yoe / 100) + doy;
    return era * 146097 + doe - 719468;
}

void js_intl_civil(double z, int *y, int *m, int *d) {
    z += 719468;
    double era = m_floor(z / 146097);
    double doe = z - era * 146097;
    double yoe = m_floor((doe - m_floor(doe / 1460) + m_floor(doe / 36524) - m_floor(doe / 146096)) / 365);
    double yy = yoe + era * 400;
    double doy = doe - (365 * yoe + m_floor(yoe / 4) - m_floor(yoe / 100));
    double mp = m_floor((5 * doy + 2) / 153);
    *d = (int)(doy - m_floor((153 * mp + 2) / 5) + 1);
    *m = (int)(mp < 10 ? mp + 3 : mp - 9);
    *y = (int)(yy + (*m <= 2));
}

typedef struct { int y, mon, d, h, mi, s, ms, wd, off; } tparts_t;

static void t_split(double t, const char *tz, i16 fixed, tparts_t *p) {
    int off = tz_offset(tz, fixed, t);
    double lt = t + off * 60000.0;
    double days = m_floor(lt / 86400000.0);
    double r = lt - days * 86400000.0;
    js_intl_civil(days, &p->y, &p->mon, &p->d);
    int ir = (int)r;
    p->h = ir / 3600000;
    p->mi = ir / 60000 % 60;
    p->s = ir / 1000 % 60;
    p->ms = ir % 1000;
    int wd = (int)m_fmod(days + 4, 7);
    if (wd < 0) wd += 7;
    p->wd = wd;
    p->off = off;
}

/* ============================================================ DateTimeFormat */
enum { F_NONE, F_NUMERIC, F_2DIGIT, F_LONG, F_SHORT, F_NARROW };   /* valores dos campos */

typedef struct {
    const loc_t *L;
    char locale[48];
    char tz[40];
    i16 tzfixed;
    u8 weekday, era, year, month, day, hour, minute, second, fsd, tzname;   /* F_* ; fsd 0..3 ; tzname 0/F_SHORT/F_LONG/... */
    u8 h12;            /* relógio de 12 h */
    u8 hc;             /* 0 h11 1 h12 2 h23 3 h24 */
    u8 dstyle, tstyle; /* 0 ausente, 1 full, 2 long, 3 medium, 4 short */
    u8 dayperiod;
} dtf_t;

static const char *const FIELD_VALS_NUM = "numeric|2-digit";
static const char *const FIELD_VALS_TXT = "narrow|short|long";
static const char *const MONTH_VALS = "numeric|2-digit|narrow|short|long";

static int dtf_field(jsv opts, const char *name, const char *vals, u8 *out) {
    int r = opt_enum(opts, name, vals, -3);
    if (r == -1 || r == -2) return -1;
    if (r == -3) { *out = F_NONE; return 0; }
    if (vals == FIELD_VALS_NUM) *out = r == 0 ? F_NUMERIC : F_2DIGIT;
    else if (vals == FIELD_VALS_TXT) *out = r == 0 ? F_NARROW : r == 1 ? F_SHORT : F_LONG;
    else *out = r == 0 ? F_NUMERIC : r == 1 ? F_2DIGIT : r == 2 ? F_NARROW : r == 3 ? F_SHORT : F_LONG;
    return 0;
}

/* required: 0 any, 1 date, 2 time; defaults: 0 date, 1 time, 2 all */
static int dtf_setup(dtf_t *D, jsv locales, jsv opts_in, int required, int defaults) {
    memset(D, 0, sizeof *D);
    if (resolve_locale(locales, D->locale, sizeof D->locale, &D->L) < 0) return -1;
    jsv opts = opts_in == JS_UNDEF ? jv_obj(js_newobj(NULL)) : coerce_opts(opts_in);
    if (opts == JS_EXC) return -1;
    int r;
    if ((r = opt_enum(opts, "localeMatcher", "lookup|best fit", 1)) < 0) return -1;
    char cal[24];
    if (opt_str(opts, "calendar", cal, sizeof cal) < 0) return -1;
    char nu[24];
    if (opt_str(opts, "numberingSystem", nu, sizeof nu) < 0) return -1;
    int h12 = opt_bool(opts, "hour12", -1);
    if (h12 == -2) return -1;
    int hc = opt_enum(opts, "hourCycle", "h11|h12|h23|h24", -3);
    if (hc == -1 || hc == -2) return -1;
    char tzs[64];
    int ht = opt_str(opts, "timeZone", tzs, sizeof tzs);
    if (ht < 0) return -1;
    if (ht) {
        if (!tz_resolve(tzs, D->tz, sizeof D->tz, &D->tzfixed)) { js_throw_err(E_RANGE, "Fuso horário inválido: %s", tzs); return -1; }
    } else snprintf(D->tz, sizeof D->tz, "UTC");
    if (dtf_field(opts, "weekday", FIELD_VALS_TXT, &D->weekday) < 0) return -1;
    if (dtf_field(opts, "era", FIELD_VALS_TXT, &D->era) < 0) return -1;
    if (dtf_field(opts, "year", FIELD_VALS_NUM, &D->year) < 0) return -1;
    if (dtf_field(opts, "month", MONTH_VALS, &D->month) < 0) return -1;
    if (dtf_field(opts, "day", FIELD_VALS_NUM, &D->day) < 0) return -1;
    u8 dp;
    if (dtf_field(opts, "dayPeriod", FIELD_VALS_TXT, &dp) < 0) return -1;
    D->dayperiod = dp;
    if (dtf_field(opts, "hour", FIELD_VALS_NUM, &D->hour) < 0) return -1;
    if (dtf_field(opts, "minute", FIELD_VALS_NUM, &D->minute) < 0) return -1;
    if (dtf_field(opts, "second", FIELD_VALS_NUM, &D->second) < 0) return -1;
    bool ex;
    int fsd = opt_num(opts, "fractionalSecondDigits", 1, 3, &ex);
    if (ex) return -1;
    D->fsd = fsd < 0 ? 0 : (u8)fsd;
    r = opt_enum(opts, "timeZoneName", "short|long|shortOffset|longOffset|shortGeneric|longGeneric", -3);
    if (r == -1 || r == -2) return -1;
    D->tzname = r == -3 ? 0 : (u8)(r + 1);
    if ((r = opt_enum(opts, "formatMatcher", "basic|best fit", 1)) < 0) return -1;
    r = opt_enum(opts, "dateStyle", "full|long|medium|short", -3);
    if (r == -1 || r == -2) return -1;
    D->dstyle = r == -3 ? 0 : (u8)(r + 1);
    r = opt_enum(opts, "timeStyle", "full|long|medium|short", -3);
    if (r == -1 || r == -2) return -1;
    D->tstyle = r == -3 ? 0 : (u8)(r + 1);
    bool has_field = D->weekday || D->era || D->year || D->month || D->day || D->dayperiod || D->hour || D->minute || D->second || D->fsd || D->tzname;
    if ((D->dstyle || D->tstyle) && has_field) { js_throw_err(E_TYPE, "dateStyle/timeStyle não podem ser usados com campos de data e hora"); return -1; }
    if ((required == 1 && D->tstyle && !D->dstyle) || (required == 2 && D->dstyle && !D->tstyle)) {
        js_throw_err(E_TYPE, required == 1 ? "timeStyle não vale para toLocaleDateString" : "dateStyle não vale para toLocaleTimeString");
        return -1;
    }
    if (!D->dstyle && !D->tstyle) {
        /* ToDateTimeOptions: sem nenhum campo pedido, os padrões */
        bool need = true;
        if (required != 2 && (D->weekday || D->year || D->month || D->day)) need = false;
        if (required != 1 && (D->dayperiod || D->hour || D->minute || D->second || D->fsd)) need = false;
        if (required == 0 && (D->weekday || D->year || D->month || D->day || D->dayperiod || D->hour || D->minute || D->second || D->fsd)) need = false;
        if (need && (defaults == 0 || defaults == 2)) D->year = D->month = D->day = F_NUMERIC;
        if (need && (defaults == 1 || defaults == 2)) D->hour = D->minute = D->second = F_NUMERIC;
    }
    bool has_hour = D->hour || D->tstyle;
    if (has_hour) {
        if (hc != -3) D->hc = (u8)hc;
        else D->hc = D->L->h12 ? 1 : 2;
        if (h12 >= 0) D->hc = h12 ? 1 : 2;
        D->h12 = D->hc <= 1;
    }
    return 0;
}

static void put_num(parts_t *P, const char *type, int v, bool two) {
    char b[16];
    snprintf(b, sizeof b, two ? "%02d" : "%d", v);
    pps(P, type, b);
}

static void put_year(parts_t *P, int y, u8 f) {
    char b[16];
    if (f == F_2DIGIT) snprintf(b, sizeof b, "%02d", ((y % 100) + 100) % 100);
    else if (y <= 0) snprintf(b, sizeof b, "%d", 1 - y);
    else snprintf(b, sizeof b, "%d", y);
    pps(P, "year", b);
}

static void put_month_name(parts_t *P, const loc_t *L, int m, u8 f) {
    if (f == F_NARROW) {
        const char *n = L->months[m - 1];
        int i = 0;
        u32 c = js_utf8_get(n, (int)strlen(n), &i);
        char b[8];
        int k = js_utf8_put(b, c >= 'a' && c <= 'z' ? c - 32 : c);
        pp(P, "month", b, k);
        return;
    }
    pps(P, "month", f == F_LONG ? L->months[m - 1] : L->months_s[m - 1]);
}

static void put_weekday(parts_t *P, const loc_t *L, int wd, u8 f) {
    if (f == F_NARROW) {
        const char *n = L->wdays[wd];
        int i = 0;
        u32 c = js_utf8_get(n, (int)strlen(n), &i);
        char b[8];
        int k = js_utf8_put(b, c >= 'a' && c <= 'z' ? c - 32 : c);
        pp(P, "weekday", b, k);
        return;
    }
    pps(P, "weekday", f == F_LONG ? L->wdays[wd] : L->wdays_s[wd]);
}

/* padrão com {W} {d} {dd} {M} {MM} {y}; M por extenso no formato mf */
static void put_pattern(parts_t *P, const char *pat, const dtf_t *D, const tparts_t *t, u8 mf, u8 wf) {
    for (const char *p = pat; *p;) {
        if (*p == '{') {
            const char *e = strchr(p, '}');
            int len = (int)(e - p - 1);
            if (len == 1 && p[1] == 'W') put_weekday(P, D->L, t->wd, wf);
            else if (len == 1 && p[1] == 'd') put_num(P, "day", t->d, D->day == F_2DIGIT);
            else if (len == 2 && p[1] == 'd') put_num(P, "day", t->d, true);
            else if (len == 1 && p[1] == 'M') put_month_name(P, D->L, t->mon, mf);
            else if (len == 2 && p[1] == 'M') put_num(P, "month", t->mon, true);
            else if (len == 1 && p[1] == 'y') put_year(P, t->y, D->year == F_2DIGIT ? F_2DIGIT : F_NUMERIC);
            p = e + 1;
            continue;
        }
        const char *q = p;
        while (*q && *q != '{') q++;
        pp(P, "literal", p, (int)(q - p));
        p = q;
    }
}

static void put_date_numeric(parts_t *P, const dtf_t *D, const tparts_t *t, bool y, bool m, bool d, bool pad, bool y2) {
    const loc_t *L = D->L;
    bool pd = pad || D->day == F_2DIGIT, pm = pad || D->month == F_2DIGIT;
    bool first = true;
#define SEP() do { if (!first) pps(P, "literal", L->dsep); first = false; } while (0)
    if (L->mdy) {
        if (m) { SEP(); put_num(P, "month", t->mon, pm); }
        if (d) { SEP(); put_num(P, "day", t->d, pd); }
    } else {
        if (d) { SEP(); put_num(P, "day", t->d, pd); }
        if (m) { SEP(); put_num(P, "month", t->mon, pm || (!d && y && !L->mdy && strcmp(L->lang, "de") && strcmp(L->lang, "es") && strcmp(L->lang, "it"))); }
    }
    if (y) { SEP(); put_year(P, t->y, y2 ? F_2DIGIT : D->year); }
#undef SEP
}

static void put_tzname(parts_t *P, const dtf_t *D, const tparts_t *t) {
    char b[24];
    if (t->off == 0 && (D->tzname == 1 || D->tzname == 2)) snprintf(b, sizeof b, !strcmp(D->L->lang, "en") || D->tzname == 1 ? "UTC" : "Tempo Universal Coordenado");
    else {
        int a = t->off < 0 ? -t->off : t->off;
        if (D->tzname == 4 || D->tzname == 2) snprintf(b, sizeof b, "GMT%c%02d:%02d", t->off < 0 ? '-' : '+', a / 60, a % 60);
        else if (a % 60) snprintf(b, sizeof b, "GMT%c%d:%02d", t->off < 0 ? '-' : '+', a / 60, a % 60);
        else snprintf(b, sizeof b, "GMT%c%d", t->off < 0 ? '-' : '+', a / 60);
        if (!t->off) snprintf(b, sizeof b, "GMT");
    }
    pps(P, "timeZoneName", b);
}

static void put_time(parts_t *P, const dtf_t *D, const tparts_t *t, bool hh, bool mm, bool ss, int fsd) {
    const loc_t *L = D->L;
    int h = t->h;
    if (D->h12) {
        h = t->h % 12;
        if (D->hc == 1 && h == 0) h = 12;
    } else if (D->hc == 3 && h == 0) h = 24;
    bool first = true;
    if (hh) { put_num(P, "hour", h, D->hour == F_2DIGIT || (!D->h12 && (L->pad_h || mm))); first = false; }
    if (mm) { if (!first) pps(P, "literal", ":"); put_num(P, "minute", t->mi, !first || D->minute == F_2DIGIT); first = false; }
    if (ss) { if (!first) pps(P, "literal", ":"); put_num(P, "second", t->s, !first || D->second == F_2DIGIT); first = false; }
    if (fsd) {
        char b[8];
        snprintf(b, sizeof b, "%03d", t->ms);
        b[fsd] = 0;
        if (!first) pps(P, "literal", !strcmp(L->lang, "en") ? "." : ",");
        pps(P, "fractionalSecond", b);
    }
    if (hh && D->h12) {
        pps(P, "literal", !strcmp(L->lang, "en") ? NNBSP : " ");
        pps(P, "dayPeriod", t->h < 12 ? L->am : L->pm);
    }
}

static void dtf_partition(parts_t *P, const dtf_t *D0, double t) {
    dtf_t Dv = *D0, *D = &Dv;
    const loc_t *L = D->L;
    tparts_t tp;
    t_split(t, D->tz, D->tzfixed, &tp);
    bool did_date = false;
    bool textual = false;
    if (D->dstyle) {
        did_date = true;
        textual = D->dstyle <= 3;
        switch (D->dstyle) {
        case 1: D->day = F_NUMERIC; put_pattern(P, L->p_wlong, D, &tp, F_LONG, F_LONG); break;
        case 2: D->day = F_NUMERIC; put_pattern(P, L->p_long, D, &tp, F_LONG, F_LONG); break;
        case 3: D->day = F_NUMERIC; D->year = F_NUMERIC; put_pattern(P, L->p_medium, D, &tp, F_SHORT, F_SHORT); break;
        default: D->year = F_NUMERIC; put_date_numeric(P, D, &tp, true, true, true, L->short_pad || L->pad_dm, L->short_y2); break;
        }
    } else if (D->year || D->month || D->day || D->weekday) {
        did_date = true;
        bool mtext = D->month >= F_LONG;
        if (mtext) {
            textual = true;
            u8 wf = D->weekday ? D->weekday : F_LONG;
            if (D->year && D->day) {
                if (D->weekday) put_pattern(P, L->p_wlong, D, &tp, D->month, wf);
                else put_pattern(P, D->month == F_LONG ? L->p_long : (strstr(L->p_medium, "{M}") ? L->p_medium : L->p_long), D, &tp, D->month, wf);
            } else if (D->year) put_pattern(P, L->p_my, D, &tp, D->month, wf);
            else if (D->day) {
                if (D->weekday) { put_weekday(P, L, tp.wd, wf); pps(P, "literal", !strcmp(L->lang, "en") && !strcmp(L->region, "US") ? ", " : !strcmp(L->lang, "fr") || !strcmp(L->lang, "it") ? " " : ", "); }
                put_pattern(P, L->p_md, D, &tp, D->month, wf);
            } else {
                if (D->weekday) { put_weekday(P, L, tp.wd, wf); pps(P, "literal", " "); }
                put_month_name(P, L, tp.mon, D->month);
            }
        } else {
            if (D->weekday) {
                put_weekday(P, L, tp.wd, D->weekday);
                if (D->year || D->month || D->day) pps(P, "literal", ", ");
                textual = !(D->year || D->month || D->day);
            }
            if (D->year || D->month || D->day) {
                if (D->month && !D->day && !D->year) put_num(P, "month", tp.mon, D->month == F_2DIGIT);
                else if (D->day && !D->month && !D->year) put_num(P, "day", tp.d, D->day == F_2DIGIT);
                else if (D->year && !D->month && !D->day) put_year(P, tp.y, D->year);
                else put_date_numeric(P, D, &tp, D->year, D->month, D->day, L->pad_dm, false);
            }
        }
    }
    bool hh = false, mm = false, ss = false;
    int fsd = 0;
    if (D->tstyle) { hh = mm = true; ss = D->tstyle <= 3; D->hour = F_NUMERIC; }
    else { hh = D->hour; mm = D->minute; ss = D->second; fsd = D->fsd; }
    if (hh || mm || ss || fsd) {
        if (did_date) pps(P, "literal", textual ? L->dt_at : L->dt_join);
        put_time(P, D, &tp, hh, mm, ss, fsd);
    }
    if (D->tstyle && D->tstyle <= 2) { pps(P, "literal", " "); dtf_t Z = *D; Z.tzname = D->tstyle == 1 ? 2 : 1; put_tzname(P, &Z, &tp); }
    else if (D->tzname) { pps(P, "literal", " "); put_tzname(P, D, &tp); }
}

static jsobj *dtf_proto;

/* ToDateTimeOptions + o valor: undefined → agora; Date → seu tempo; senão ToNumber */
static int dtf_time(jsv v, double *t) {
    if (v == JS_UNDEF) { extern double js_date_now(void); *t = js_date_now(); return 0; }
    if (jv_iscls(v, CL_DATE)) *t = jv_o(v)->u.date;
    else { *t = js_tonum(v); if (js_pending()) return -1; }
    if (*t != *t || m_abs(*t) > 8.64e15) { js_throw_err(E_RANGE, "Data inválida"); return -1; }
    *t = m_trunc(*t);
    return 0;
}

NATIVE(dtf_ctor) {
    UNUSED_ARGS;
    dtf_t *D;
    jsobj *o = intl_new(dtf_proto, K_DTF, sizeof(dtf_t), (void **)&D);
    if (!o) return JS_EXC;
    dtf_t tmp;
    if (dtf_setup(&tmp, ARG(0), ARG(1), 0, 0) < 0) return JS_EXC;
    *D = tmp;
    return jv_obj(o);
}

NATIVE(dtf_bound_format) {
    UNUSED_ARGS;
    dtf_t *D = intl_state(self->u.nat.data, K_DTF, "format");
    if (!D) return JS_EXC;
    double t;
    if (dtf_time(ARG(0), &t) < 0) return JS_EXC;
    parts_t P = {0};
    dtf_partition(&P, D, t);
    return parts_string(&P);
}

NATIVE(dtf_format_get) {
    UNUSED_ARGS;
    if (!intl_state(thisv, K_DTF, "Intl.DateTimeFormat.prototype.format")) return JS_EXC;
    jsobj *f = js_newnative(dtf_bound_format, "", 1, 0);
    f->u.nat.data = thisv;
    return jv_obj(f);
}

NATIVE(dtf_format_parts) {
    UNUSED_ARGS;
    dtf_t *D = intl_state(thisv, K_DTF, "Intl.DateTimeFormat.prototype.formatToParts");
    if (!D) return JS_EXC;
    double t;
    if (dtf_time(ARG(0), &t) < 0) return JS_EXC;
    parts_t P = {0};
    dtf_partition(&P, D, t);
    return parts_array(&P, NULL, NULL);
}

NATIVE(dtf_format_range) {
    UNUSED_ARGS;
    dtf_t *D = intl_state(thisv, K_DTF, "Intl.DateTimeFormat.prototype.formatRange");
    if (!D) return JS_EXC;
    if (ARG(0) == JS_UNDEF || ARG(1) == JS_UNDEF) return js_throw_err(E_TYPE, "formatRange precisa de início e fim");
    double a, b;
    if (dtf_time(ARG(0), &a) < 0 || dtf_time(ARG(1), &b) < 0) return JS_EXC;
    parts_t P = {0}, Q = {0};
    dtf_partition(&P, D, a);
    dtf_partition(&Q, D, b);
    jsv sa = parts_string(&P), sbv = parts_string(&Q);
    if (!strcmp(jv_s(sa)->d, jv_s(sbv)->d)) return sa;
    return jv_str(js_str_fmt("%s – %s", jv_s(sa)->d, jv_s(sbv)->d));
}

NATIVE(dtf_resolved) {
    UNUSED_ARGS;
    dtf_t *D = intl_state(thisv, K_DTF, "Intl.DateTimeFormat.prototype.resolvedOptions");
    if (!D) return JS_EXC;
    jsobj *o = js_newobj(J.realm->p_object);
    static const char *fv[] = {NULL, "numeric", "2-digit", "long", "short", "narrow"};
    static const char *st[] = {NULL, "full", "long", "medium", "short"};
    static const char *hcs[] = {"h11", "h12", "h23", "h24"};
    static const char *tzn[] = {NULL, "short", "long", "shortOffset", "longOffset", "shortGeneric", "longGeneric"};
    put_s(o, "locale", D->locale);
    put_s(o, "calendar", "gregory");
    put_s(o, "numberingSystem", "latn");
    put_s(o, "timeZone", D->tz);
    if (D->hour || D->tstyle) { put_s(o, "hourCycle", hcs[D->hc]); js_defn(o, "hour12", jv_bool(D->h12), 0); }
    if (D->weekday) put_s(o, "weekday", fv[D->weekday]);
    if (D->era) put_s(o, "era", fv[D->era]);
    if (D->year) put_s(o, "year", fv[D->year]);
    if (D->month) put_s(o, "month", fv[D->month]);
    if (D->day) put_s(o, "day", fv[D->day]);
    if (D->hour) put_s(o, "hour", fv[D->hour]);
    if (D->minute) put_s(o, "minute", D->hour ? "2-digit" : fv[D->minute]);
    if (D->second) put_s(o, "second", fv[D->second] && D->minute ? "2-digit" : fv[D->second]);
    if (D->fsd) put_n(o, "fractionalSecondDigits", D->fsd);
    if (D->tzname) put_s(o, "timeZoneName", tzn[D->tzname]);
    if (D->dstyle) put_s(o, "dateStyle", st[D->dstyle]);
    if (D->tstyle) put_s(o, "timeStyle", st[D->tstyle]);
    return jv_obj(o);
}

/* Date.prototype.toLocaleString / toLocaleDateString / toLocaleTimeString */
NATIVE(date_tolocale) {
    UNUSED_ARGS;
    if (!jv_iscls(thisv, CL_DATE)) return js_throw_err(E_TYPE, "Este objeto não é uma Date");
    double t = jv_o(thisv)->u.date;
    if (t != t) return jv_str(js_strz("Invalid Date"));
    int kind = self->u.nat.magic;   /* 0 tudo, 1 data, 2 hora */
    dtf_t D;
    if (dtf_setup(&D, ARG(0), ARG(1), kind, kind == 0 ? 2 : kind == 1 ? 0 : 1) < 0) return JS_EXC;
    parts_t P = {0};
    dtf_partition(&P, &D, t);
    return parts_string(&P);
}

/* ============================================================ Collator */
typedef struct {
    const loc_t *L;
    char locale[48];
    u8 usage;          /* 0 sort 1 search */
    u8 sens;           /* 0 base 1 accent 2 case 3 variant */
    u8 ignore_punct, numeric;
    u8 casefirst;      /* 0 false 1 upper 2 lower */
} coll_t;

/* letra-base de Latim-1 e Latim Estendido-A (a forma sem acento, minúscula) */
static u32 base_letter(u32 c) {
    static const char l1[] = "aaaaaaaceeeeiiiidnooooo\0ouuuuyty";                                 /* U+00E0..U+00FF */
    static const char ea[] = "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiiijjkkklllllllllllnnnnnnnnnoooooooorrrrrrsssssssstttttuuuuuuuuuuuuwwyyyzzzzzzs";
    if (c >= 'A' && c <= 'Z') return c + 32;
    if (c >= 0xC0 && c <= 0xDE && c != 0xD7) c += 0x20;
    if (c >= 0xE0 && c <= 0xFF && c != 0xF7) return l1[c - 0xE0] ? (u32)l1[c - 0xE0] : c;
    if (c == 0xDF) return 's';
    if (c >= 0x100 && c <= 0x17F) { u32 i = c - 0x100; return i < sizeof ea - 1 ? (u32)ea[i] : c; }
    return c;
}

static bool is_upper_cp(u32 c) { return (c >= 'A' && c <= 'Z') || (c >= 0xC0 && c <= 0xDE && c != 0xD7) || (c >= 0x100 && c <= 0x17F && !(c & 1) && c != 0x138); }
static bool is_combining(u32 c) { return (c >= 0x300 && c <= 0x36F) || (c >= 0x1AB0 && c <= 0x1AFF) || (c >= 0x20D0 && c <= 0x20FF); }
static bool is_digit_cp(u32 c) { return c >= '0' && c <= '9'; }
static bool is_letter_cp(u32 c) { return is_alpha((char)(c < 128 ? c : 0)) || (c >= 0xC0 && c != 0xD7 && c != 0xF7 && c < 0x2000) || c >= 0x3040; }

/* classe primária: espaços e pontuação < símbolos < dígitos < letras (a ordem raiz do UCA) */
static int pclass(u32 c) {
    if (c == ' ' || c == '\t' || c == '\n' || c == 0xA0 || c == '_' || c == '-' || c == ',' || c == ';' || c == ':' || c == '!' ||
        c == '?' || c == '.' || c == '\'' || c == '"' || c == '(' || c == ')' || c == '[' || c == ']' || c == '{' || c == '}' ||
        c == '@' || c == '*' || c == '/' || c == '\\' || c == '&' || c == '#' || c == '%' || c == 0x2014 || c == 0x2013 ||
        (c >= 0x2018 && c <= 0x201F))
        return 1;
    if (is_digit_cp(c)) return 3;
    if (is_letter_cp(c)) return 4;
    return 2;
}

static bool is_punct_cp(u32 c) { return pclass(c) == 1; }

typedef struct { const char *s; int n, i; } cit_t;

/* próximo elemento primário: letra-base, dígito (ou número inteiro, com numeric), pontuação; 0 no fim */
static int coll_next(const coll_t *C, cit_t *it, u32 *prim, double *num, int *len_out) {
    for (;;) {
        if (it->i >= it->n) return 0;
        int st = it->i;
        u32 c = js_utf8_get(it->s, it->n, &it->i);
        if (is_combining(c)) continue;
        if (C->ignore_punct && is_punct_cp(c)) continue;
        if (C->numeric && is_digit_cp(c)) {
            double v = c - '0';
            int digs = 1;
            while (it->i < it->n && is_digit_cp((u8)it->s[it->i])) { v = v * 10 + (it->s[it->i] - '0'); it->i++; digs++; }
            *num = v;
            *len_out = digs;
            *prim = 0;
            return 3;
        }
        *prim = base_letter(c);
        *len_out = it->i - st;
        return pclass(c);
    }
}

static int coll_compare(const coll_t *C, jsstr *a, jsstr *b) {
    cit_t x = {a->d, (int)a->len, 0}, y = {b->d, (int)b->len, 0};
    /* nível 1: letras-base e números */
    for (;;) {
        u32 pa = 0, pb = 0; double na = 0, nb = 0; int la, lb;
        int ca = coll_next(C, &x, &pa, &na, &la), cb = coll_next(C, &y, &pb, &nb, &lb);
        if (!ca || !cb) { if (ca != cb) return ca ? 1 : -1; break; }
        if (ca != cb) return ca < cb ? -1 : 1;
        if (C->numeric && ca == 3 && pa == 0 && pb == 0) { if (na != nb) return na < nb ? -1 : 1; continue; }
        if (pa != pb) return pa < pb ? -1 : 1;
    }
    if (C->sens == 0) return 0;
    /* nível 2: acentos (a forma sem acento antes) */
    if (C->sens == 1 || C->sens == 3) {
        int i = 0, j = 0;
        while (i < (int)a->len && j < (int)b->len) {
            u32 ca = js_utf8_get(a->d, (int)a->len, &i), cb = js_utf8_get(b->d, (int)b->len, &j);
            if (C->ignore_punct) { while (is_punct_cp(ca) && i < (int)a->len) ca = js_utf8_get(a->d, (int)a->len, &i); while (is_punct_cp(cb) && j < (int)b->len) cb = js_utf8_get(b->d, (int)b->len, &j); }
            u32 la = ca >= 'A' && ca <= 'Z' ? ca + 32 : (ca >= 0xC0 && ca <= 0xDE && ca != 0xD7 ? ca + 32 : ca);
            u32 lb = cb >= 'A' && cb <= 'Z' ? cb + 32 : (cb >= 0xC0 && cb <= 0xDE && cb != 0xD7 ? cb + 32 : cb);
            if (ca >= 0x100 && ca <= 0x17F && !(ca & 1)) la = ca + 1;
            if (cb >= 0x100 && cb <= 0x17F && !(cb & 1)) lb = cb + 1;
            bool aa = base_letter(la) != la || is_combining(la), ab = base_letter(lb) != lb || is_combining(lb);
            if (la != lb && aa != ab) return aa ? 1 : -1;
            if (la != lb && aa && ab) return la < lb ? -1 : 1;
        }
        if (i < (int)a->len || j < (int)b->len) {
            /* sobra só de marcas combinantes */
            return i < (int)a->len ? 1 : -1;
        }
    }
    /* nível 3: maiúsculas e minúsculas (minúscula antes, salvo caseFirst upper) */
    if (C->sens >= 2) {
        int i = 0, j = 0;
        while (i < (int)a->len && j < (int)b->len) {
            u32 ca = js_utf8_get(a->d, (int)a->len, &i), cb = js_utf8_get(b->d, (int)b->len, &j);
            bool ua = is_upper_cp(ca), ub = is_upper_cp(cb);
            if (ua != ub) return (ua ? 1 : -1) * (C->casefirst == 1 ? -1 : 1);
        }
    }
    if (C->sens == 3) {
        int c = js_str_cmp(a, b);
        return c < 0 ? -1 : c > 0 ? 1 : 0;
    }
    return 0;
}

static int coll_setup(coll_t *C, jsv locales, jsv opts_in) {
    memset(C, 0, sizeof *C);
    if (resolve_locale(locales, C->locale, sizeof C->locale, &C->L) < 0) return -1;
    jsv opts = coerce_opts(opts_in);
    if (opts == JS_EXC) return -1;
    int r;
    if ((r = opt_enum(opts, "usage", "sort|search", 0)) < 0) return -1;
    C->usage = (u8)r;
    if ((r = opt_enum(opts, "localeMatcher", "lookup|best fit", 1)) < 0) return -1;
    char co[24];
    if (opt_str(opts, "collation", co, sizeof co) < 0) return -1;
    if ((r = opt_bool(opts, "numeric", 0)) < 0) return -1;
    C->numeric = (u8)r;
    if ((r = opt_enum(opts, "caseFirst", "upper|lower|false", 2)) < 0) return -1;
    C->casefirst = r == 0 ? 1 : r == 1 ? 2 : 0;
    if ((r = opt_enum(opts, "sensitivity", "base|accent|case|variant", 3)) < 0) return -1;
    C->sens = (u8)r;
    if ((r = opt_bool(opts, "ignorePunctuation", 0)) < 0) return -1;
    C->ignore_punct = (u8)r;
    return 0;
}

static jsobj *coll_proto;

NATIVE(coll_ctor) {
    UNUSED_ARGS;
    coll_t *C;
    jsobj *o = intl_new(coll_proto, K_COLL, sizeof(coll_t), (void **)&C);
    if (!o) return JS_EXC;
    coll_t tmp;
    if (coll_setup(&tmp, ARG(0), ARG(1)) < 0) return JS_EXC;
    *C = tmp;
    return jv_obj(o);
}

NATIVE(coll_bound_compare) {
    UNUSED_ARGS;
    coll_t *C = intl_state(self->u.nat.data, K_COLL, "compare");
    if (!C) return JS_EXC;
    jsstr *a = js_tostr(ARG(0));
    if (!a) return JS_EXC;
    jsstr *b = js_tostr(ARG(1));
    if (!b) return JS_EXC;
    return jv_int(coll_compare(C, a, b));
}

NATIVE(coll_compare_get) {
    UNUSED_ARGS;
    if (!intl_state(thisv, K_COLL, "Intl.Collator.prototype.compare")) return JS_EXC;
    jsobj *f = js_newnative(coll_bound_compare, "", 2, 0);
    f->u.nat.data = thisv;
    return jv_obj(f);
}

NATIVE(coll_resolved) {
    UNUSED_ARGS;
    coll_t *C = intl_state(thisv, K_COLL, "Intl.Collator.prototype.resolvedOptions");
    if (!C) return JS_EXC;
    jsobj *o = js_newobj(J.realm->p_object);
    static const char *sens[] = {"base", "accent", "case", "variant"};
    put_s(o, "locale", C->locale);
    put_s(o, "usage", C->usage ? "search" : "sort");
    put_s(o, "sensitivity", sens[C->sens]);
    js_defn(o, "ignorePunctuation", jv_bool(C->ignore_punct), 0);
    put_s(o, "collation", "default");
    js_defn(o, "numeric", jv_bool(C->numeric), 0);
    put_s(o, "caseFirst", C->casefirst == 1 ? "upper" : C->casefirst == 2 ? "lower" : "false");
    return jv_obj(o);
}

/* String.prototype.localeCompare(that, locales, options) */
NATIVE(str_localecompare) {
    UNUSED_ARGS;
    if (jv_isnullish(thisv)) return js_throw_err(E_TYPE, "String.prototype.localeCompare chamado em null ou undefined");
    jsstr *a = js_tostr(thisv);
    if (!a) return JS_EXC;
    jsstr *b = js_tostr(ARG(0));
    if (!b) return JS_EXC;
    coll_t C;
    if (coll_setup(&C, ARG(1), ARG(2)) < 0) return JS_EXC;
    return jv_int(coll_compare(&C, a, b));
}

/* ============================================================ PluralRules */
typedef struct { const loc_t *L; char locale[48]; u8 ordinal; nf_t nf; } pr_t;
static jsobj *pr_proto;

NATIVE(pr_ctor) {
    UNUSED_ARGS;
    if (!(flags & NF_NEW)) return js_throw_err(E_TYPE, "Intl.PluralRules precisa de new");
    pr_t *R;
    jsobj *o = intl_new(pr_proto, K_PR, sizeof(pr_t), (void **)&R);
    if (!o) return JS_EXC;
    pr_t tmp;
    memset(&tmp, 0, sizeof tmp);
    if (nf_setup(&tmp.nf, ARG(0), ARG(1)) < 0) return JS_EXC;
    tmp.nf.style = 0; tmp.nf.notation = tmp.nf.notation == 3 ? 3 : 0; tmp.nf.grouping = 0; tmp.nf.sign = 1;
    tmp.L = tmp.nf.L;
    memcpy(tmp.locale, tmp.nf.locale, sizeof tmp.locale);
    jsv opts = coerce_opts(ARG(1));
    if (opts == JS_EXC) return JS_EXC;
    int r = opt_enum(opts, "type", "cardinal|ordinal", 0);
    if (r < 0) return JS_EXC;
    tmp.ordinal = (u8)r;
    *R = tmp;
    return jv_obj(o);
}

static const char *pr_select_num(pr_t *R, double x) {
    if (x != x || !m_isfinite(x)) return "other";
    char ip[340], fp[130];
    int mag;
    nf_digits(&R->nf, x < 0 ? -x : x, x < 0, ip, fp, &mag);
    return plural_cat(R->L, plop_from(ip, fp), R->ordinal);
}

NATIVE(pr_select) {
    UNUSED_ARGS;
    pr_t *R = intl_state(thisv, K_PR, "Intl.PluralRules.prototype.select");
    if (!R) return JS_EXC;
    double x = js_tonum(ARG(0));
    if (js_pending()) return JS_EXC;
    return jv_str(js_strz(pr_select_num(R, x)));
}

NATIVE(pr_select_range) {
    UNUSED_ARGS;
    pr_t *R = intl_state(thisv, K_PR, "Intl.PluralRules.prototype.selectRange");
    if (!R) return JS_EXC;
    if (ARG(0) == JS_UNDEF || ARG(1) == JS_UNDEF) return js_throw_err(E_TYPE, "selectRange precisa de início e fim");
    double a = js_tonum(ARG(0));
    if (js_pending()) return JS_EXC;
    double b = js_tonum(ARG(1));
    if (js_pending()) return JS_EXC;
    if (a != a || b != b) return js_throw_err(E_RANGE, "selectRange com NaN");
    return jv_str(js_strz(pr_select_num(R, b)));
}

static jsv csv_array(const char *csv) {
    jsobj *a = js_newarr(0);
    const char *p = csv;
    while (*p) {
        const char *e = strchr(p, ',');
        int len = e ? (int)(e - p) : (int)strlen(p);
        js_arr_push(a, jv_str(js_strn(p, len)));
        if (!e) break;
        p = e + 1;
    }
    return jv_obj(a);
}

NATIVE(pr_resolved) {
    UNUSED_ARGS;
    pr_t *R = intl_state(thisv, K_PR, "Intl.PluralRules.prototype.resolvedOptions");
    if (!R) return JS_EXC;
    jsobj *o = js_newobj(J.realm->p_object);
    put_s(o, "locale", R->locale);
    put_s(o, "type", R->ordinal ? "ordinal" : "cardinal");
    put_n(o, "minimumIntegerDigits", R->nf.minInt);
    if (R->nf.rtype != RT_SIG) { put_n(o, "minimumFractionDigits", R->nf.minFD); put_n(o, "maximumFractionDigits", R->nf.maxFD); }
    if (R->nf.rtype != RT_FRAC) { put_n(o, "minimumSignificantDigits", R->nf.minSD); put_n(o, "maximumSignificantDigits", R->nf.maxSD); }
    js_defn(o, "pluralCategories", csv_array(plural_cats(R->L, R->ordinal)), 0);
    put_n(o, "roundingIncrement", 1);
    put_s(o, "roundingMode", rm_name(R->nf.rmode));
    put_s(o, "roundingPriority", "auto");
    put_s(o, "trailingZeroDisplay", R->nf.tzd ? "stripIfInteger" : "auto");
    return jv_obj(o);
}

/* ============================================================ RelativeTimeFormat */
typedef struct { const loc_t *L; char locale[48]; u8 style, numeric; nf_t nf; } rtf_t;
static jsobj *rtf_proto;

static const char *const RT_UNITS = "second|minute|hour|day|week|month|quarter|year";

typedef struct { const char *en1, *enn, *pt1, *ptn, *es1, *esn, *fr1, *frn, *de1, *den, *it1, *itn; } rtw_t;
static const rtw_t RTW[8] = {
    {"second", "seconds", "segundo", "segundos", "segundo", "segundos", "seconde", "secondes", "Sekunde", "Sekunden", "secondo", "secondi"},
    {"minute", "minutes", "minuto", "minutos", "minuto", "minutos", "minute", "minutes", "Minute", "Minuten", "minuto", "minuti"},
    {"hour", "hours", "hora", "horas", "hora", "horas", "heure", "heures", "Stunde", "Stunden", "ora", "ore"},
    {"day", "days", "dia", "dias", "día", "días", "jour", "jours", "Tag", "Tagen", "giorno", "giorni"},
    {"week", "weeks", "semana", "semanas", "semana", "semanas", "semaine", "semaines", "Woche", "Wochen", "settimana", "settimane"},
    {"month", "months", "mês", "meses", "mes", "meses", "mois", "mois", "Monat", "Monaten", "mese", "mesi"},
    {"quarter", "quarters", "trimestre", "trimestres", "trimestre", "trimestres", "trimestre", "trimestres", "Quartal", "Quartalen", "trimestre", "trimestri"},
    {"year", "years", "ano", "anos", "año", "años", "an", "ans", "Jahr", "Jahren", "anno", "anni"},
};
static const char *const RT_SHORT_EN[8] = {"sec.", "min.", "hr.", "day", "wk.", "mo.", "qtr.", "yr."};
static const char *const RT_SHORT_PT[8] = {"seg.", "min.", "h", "dia", "sem.", "mês", "trim.", "ano"};

static int rt_unit(jsv v) {
    jsstr *s = js_tostr(v);
    if (!s) return -2;
    char b[16];
    snprintf(b, sizeof b, "%s", s->d);
    int l = (int)strlen(b);
    if (l > 1 && b[l - 1] == 's') b[l - 1] = 0;
    const char *p = RT_UNITS;
    for (int i = 0; i < 8; i++) {
        const char *e = strchr(p, '|');
        int len = e ? (int)(e - p) : (int)strlen(p);
        if ((int)strlen(b) == len && !memcmp(b, p, (usize)len)) return i;
        p = e ? e + 1 : p;
    }
    js_throw_err(E_RANGE, "Unidade inválida: %s", s->d);
    return -1;
}

static const char *rt_auto(const loc_t *L, int u, double v) {
    bool pt = !strcmp(L->lang, "pt"), en = !strcmp(L->lang, "en"), es = !strcmp(L->lang, "es"), fr = !strcmp(L->lang, "fr");
    if (v == 0) {
        if (u == 0) return en ? "now" : pt ? "agora" : es ? "ahora" : fr ? "maintenant" : NULL;
        if (u == 3) return en ? "today" : pt ? "hoje" : es ? "hoy" : fr ? "aujourd’hui" : !strcmp(L->lang, "de") ? "heute" : "oggi";
        if (u == 4) return en ? "this week" : pt ? "esta semana" : es ? "esta semana" : NULL;
        if (u == 5) return en ? "this month" : pt ? "este mês" : es ? "este mes" : NULL;
        if (u == 7) return en ? "this year" : pt ? "este ano" : es ? "este año" : NULL;
    }
    if (v == 1) {
        if (u == 3) return en ? "tomorrow" : pt ? "amanhã" : es ? "mañana" : fr ? "demain" : !strcmp(L->lang, "de") ? "morgen" : "domani";
        if (u == 4) return en ? "next week" : pt ? "próxima semana" : es ? "la próxima semana" : NULL;
        if (u == 5) return en ? "next month" : pt ? "próximo mês" : es ? "el próximo mes" : NULL;
        if (u == 7) return en ? "next year" : pt ? "próximo ano" : es ? "el próximo año" : NULL;
    }
    if (v == -1) {
        if (u == 3) return en ? "yesterday" : pt ? "ontem" : es ? "ayer" : fr ? "hier" : !strcmp(L->lang, "de") ? "gestern" : "ieri";
        if (u == 4) return en ? "last week" : pt ? "semana passada" : es ? "la semana pasada" : NULL;
        if (u == 5) return en ? "last month" : pt ? "mês passado" : es ? "el mes pasado" : NULL;
        if (u == 7) return en ? "last year" : pt ? "ano passado" : es ? "el año pasado" : NULL;
    }
    if (v == 2 && u == 3 && pt) return "depois de amanhã";
    if (v == -2 && u == 3 && pt) return "anteontem";
    return NULL;
}

static void rtf_partition(parts_t *P, rtf_t *R, double v, int u) {
    const loc_t *L = R->L;
    bool negz = v < 0 || (v == 0 && 1 / v < 0);
    if (R->numeric == 1) { const char *w = rt_auto(L, u, v); if (w) { pps(P, "literal", w); return; } }
    parts_t num = {0};
    char ip[340], fp[130];
    nf_body(&num, &R->nf, negz ? -v : v, negz, ip, fp);
    bool one = !strcmp(plural_cat(L, plop_from(ip, fp), false), "one");
    const rtw_t *w = &RTW[u];
    const char *g = L->lang;
    const char *word;
    if (!strcmp(g, "pt")) word = R->style ? RT_SHORT_PT[u] : (one ? w->pt1 : w->ptn);
    else if (!strcmp(g, "es")) word = one ? w->es1 : w->esn;
    else if (!strcmp(g, "fr")) word = one ? w->fr1 : w->frn;
    else if (!strcmp(g, "de")) word = one ? w->de1 : (negz ? w->den : (u == 3 ? "Tagen" : w->den));
    else if (!strcmp(g, "it")) word = one ? w->it1 : w->itn;
    else word = R->style ? RT_SHORT_EN[u] : (one ? w->en1 : w->enn);
    if (!strcmp(g, "de") && !negz) {   /* "in 3 Tagen", "in 1 Tag" */
        static const char *de_fut1[8] = {"Sekunde", "Minute", "Stunde", "Tag", "Woche", "Monat", "Quartal", "Jahr"};
        if (one) word = de_fut1[u];
    }
    if (!strcmp(g, "de") && negz && one) {
        static const char *de_past1[8] = {"Sekunde", "Minute", "Stunde", "Tag", "Woche", "Monat", "Quartal", "Jahr"};
        word = de_past1[u];
    }
    const char *pre, *post;
    if (!strcmp(g, "pt")) { pre = negz ? "há " : "em "; post = ""; }
    else if (!strcmp(g, "es")) { pre = negz ? "hace " : "dentro de "; post = ""; }
    else if (!strcmp(g, "fr")) { pre = negz ? "il y a " : "dans "; post = ""; }
    else if (!strcmp(g, "de")) { pre = negz ? "vor " : "in "; post = ""; }
    else if (!strcmp(g, "it")) { pre = negz ? "" : "tra "; post = negz ? " fa" : ""; }
    else { pre = negz ? "" : "in "; post = negz ? " ago" : ""; }
    pps(P, "literal", pre);
    for (int i = 0; i < num.n; i++) pp(P, num.p[i].type, num.sb.p + num.p[i].off, num.p[i].len);
    sb_free(&num.sb);
    pps(P, "literal", " ");
    pps(P, "literal", word);
    pps(P, "literal", post);
}

NATIVE(rtf_ctor) {
    UNUSED_ARGS;
    if (!(flags & NF_NEW)) return js_throw_err(E_TYPE, "Intl.RelativeTimeFormat precisa de new");
    rtf_t *R;
    jsobj *o = intl_new(rtf_proto, K_RTF, sizeof(rtf_t), (void **)&R);
    if (!o) return JS_EXC;
    rtf_t tmp;
    memset(&tmp, 0, sizeof tmp);
    if (resolve_locale(ARG(0), tmp.locale, sizeof tmp.locale, &tmp.L) < 0) return JS_EXC;
    jsv opts = coerce_opts(ARG(1));
    if (opts == JS_EXC) return JS_EXC;
    int r;
    if ((r = opt_enum(opts, "localeMatcher", "lookup|best fit", 1)) < 0) return JS_EXC;
    char nu[16];
    if (opt_str(opts, "numberingSystem", nu, sizeof nu) < 0) return JS_EXC;
    if ((r = opt_enum(opts, "style", "long|short|narrow", 0)) < 0) return JS_EXC;
    tmp.style = (u8)r;
    if ((r = opt_enum(opts, "numeric", "always|auto", 0)) < 0) return JS_EXC;
    tmp.numeric = (u8)r;
    if (nf_setup(&tmp.nf, ARG(0), JS_UNDEF) < 0) return JS_EXC;
    *R = tmp;
    return jv_obj(o);
}

static jsv rtf_do(jsv thisv, int argc, jsv *argv, bool parts) {
    rtf_t *R = intl_state(thisv, K_RTF, parts ? "Intl.RelativeTimeFormat.prototype.formatToParts" : "Intl.RelativeTimeFormat.prototype.format");
    if (!R) return JS_EXC;
    double v = js_tonum(ARG(0));
    if (js_pending()) return JS_EXC;
    int u = rt_unit(ARG(1));
    if (u < 0) return JS_EXC;
    if (!m_isfinite(v)) return js_throw_err(E_RANGE, "Valor inválido para RelativeTimeFormat");
    parts_t P = {0};
    rtf_partition(&P, R, v, u);
    if (!parts) return parts_string(&P);
    static const char *un[] = {"second", "minute", "hour", "day", "week", "month", "quarter", "year"};
    jsobj *a = js_newarr(0);
    for (int i = 0; i < P.n; i++) {
        jsobj *o = js_newobj(J.realm->p_object);
        js_defn(o, "type", jv_str(js_strz(P.p[i].type)), 0);
        js_defn(o, "value", jv_str(js_strn(P.sb.p + P.p[i].off, P.p[i].len)), 0);
        if (strcmp(P.p[i].type, "literal")) js_defn(o, "unit", jv_str(js_strz(un[u])), 0);
        js_arr_push(a, jv_obj(o));
    }
    sb_free(&P.sb);
    return jv_obj(a);
}

NATIVE(rtf_format) { UNUSED_ARGS; return rtf_do(thisv, argc, argv, false); }
NATIVE(rtf_format_parts) { UNUSED_ARGS; return rtf_do(thisv, argc, argv, true); }

NATIVE(rtf_resolved) {
    UNUSED_ARGS;
    rtf_t *R = intl_state(thisv, K_RTF, "Intl.RelativeTimeFormat.prototype.resolvedOptions");
    if (!R) return JS_EXC;
    jsobj *o = js_newobj(J.realm->p_object);
    static const char *st[] = {"long", "short", "narrow"};
    put_s(o, "locale", R->locale);
    put_s(o, "style", st[R->style]);
    put_s(o, "numeric", R->numeric ? "auto" : "always");
    put_s(o, "numberingSystem", "latn");
    return jv_obj(o);
}

/* ============================================================ ListFormat */
typedef struct { const loc_t *L; char locale[48]; u8 type, style; } lf_t;   /* type 0 conjunction 1 disjunction 2 unit */
static jsobj *lf_proto;

NATIVE(lf_ctor) {
    UNUSED_ARGS;
    if (!(flags & NF_NEW)) return js_throw_err(E_TYPE, "Intl.ListFormat precisa de new");
    lf_t *F;
    jsobj *o = intl_new(lf_proto, K_LF, sizeof(lf_t), (void **)&F);
    if (!o) return JS_EXC;
    lf_t tmp;
    memset(&tmp, 0, sizeof tmp);
    if (resolve_locale(ARG(0), tmp.locale, sizeof tmp.locale, &tmp.L) < 0) return JS_EXC;
    jsv opts = ARG(1);
    if (opts != JS_UNDEF && !jv_isobj(opts)) return js_throw_err(E_TYPE, "As opções de ListFormat devem ser um objeto");
    int r;
    if ((r = opt_enum(opts, "localeMatcher", "lookup|best fit", 1)) < 0) return JS_EXC;
    if ((r = opt_enum(opts, "type", "conjunction|disjunction|unit", 0)) < 0) return JS_EXC;
    tmp.type = (u8)r;
    if ((r = opt_enum(opts, "style", "long|short|narrow", 0)) < 0) return JS_EXC;
    tmp.style = (u8)r;
    *F = tmp;
    return jv_obj(o);
}

static int lf_items(jsv list, jsobj **out) {
    jsobj *a = js_newarr(0);
    *out = a;
    if (list == JS_UNDEF) return 0;
    jsv it = js_iter_open(list);
    if (it == JS_EXC) return -1;
    for (;;) {
        jsv v;
        int r = js_iter_step(it, &v);
        if (r < 0) return -1;
        if (!r) break;
        if (!jv_isstr(v)) { js_throw_err(E_TYPE, "ListFormat aceita só strings"); return -1; }
        js_arr_push(a, v);
    }
    return 0;
}

static void lf_partition(parts_t *P, lf_t *F, jsobj *items) {
    const loc_t *L = F->L;
    u32 n = items->alen;
    const char *word = F->type == 1 ? L->or_ : L->and_;
    if (F->type == 0 && F->style == 1 && !strcmp(L->lang, "en")) word = "&";
    for (u32 i = 0; i < n; i++) {
        if (i) {
            if (i == n - 1) {
                if (F->type == 2) pps(P, "literal", F->style == 2 ? " " : ", ");
                else if (F->type == 0 && F->style == 2 && !strcmp(L->lang, "en")) pps(P, "literal", ", ");
                else {
                    sbuf_t sb = {0};
                    bool comma = L->oxford && n > 2;
                    sb_printf(&sb, "%s %s ", comma ? "," : "", word);
                    pp(P, "literal", sb.p, sb.len);
                    sb_free(&sb);
                }
            } else pps(P, "literal", F->type == 2 && F->style == 2 ? " " : ", ");
        }
        jsstr *s = jv_s(items->arr[i]);
        pp(P, "element", s->d, (int)s->len);
    }
}

NATIVE(lf_format) {
    UNUSED_ARGS;
    lf_t *F = intl_state(thisv, K_LF, "Intl.ListFormat.prototype.format");
    if (!F) return JS_EXC;
    jsobj *items;
    if (lf_items(ARG(0), &items) < 0) return JS_EXC;
    parts_t P = {0};
    lf_partition(&P, F, items);
    return parts_string(&P);
}

NATIVE(lf_format_parts) {
    UNUSED_ARGS;
    lf_t *F = intl_state(thisv, K_LF, "Intl.ListFormat.prototype.formatToParts");
    if (!F) return JS_EXC;
    jsobj *items;
    if (lf_items(ARG(0), &items) < 0) return JS_EXC;
    parts_t P = {0};
    lf_partition(&P, F, items);
    return parts_array(&P, NULL, NULL);
}

NATIVE(lf_resolved) {
    UNUSED_ARGS;
    lf_t *F = intl_state(thisv, K_LF, "Intl.ListFormat.prototype.resolvedOptions");
    if (!F) return JS_EXC;
    jsobj *o = js_newobj(J.realm->p_object);
    static const char *ty[] = {"conjunction", "disjunction", "unit"};
    static const char *st[] = {"long", "short", "narrow"};
    put_s(o, "locale", F->locale);
    put_s(o, "type", ty[F->type]);
    put_s(o, "style", st[F->style]);
    return jv_obj(o);
}

/* ============================================================ Locale */
typedef struct { ltag_t t; char cal[16], hc[8], kf[8], co[16], nu[16]; u8 kn; } locobj_t;
static jsobj *loc_proto;

NATIVE(loc_ctor) {
    UNUSED_ARGS;
    if (!(flags & NF_NEW)) return js_throw_err(E_TYPE, "Intl.Locale precisa de new");
    jsv tag = ARG(0);
    if (!jv_isstr(tag) && !jv_isobj(tag)) return js_throw_err(E_TYPE, "Intl.Locale: a etiqueta deve ser string ou objeto");
    locobj_t *L;
    jsobj *o = intl_new(loc_proto, K_LOC, sizeof(locobj_t), (void **)&L);
    if (!o) return JS_EXC;
    locobj_t tmp;
    memset(&tmp, 0, sizeof tmp);
    if (jv_iscls(tag, CL_INTL)) {
        locobj_t *src = intl_state(tag, K_LOC, "Intl.Locale");
        if (!src) return JS_EXC;
        tmp = *src;
    } else {
        jsstr *s = js_tostr(tag);
        if (!s) return JS_EXC;
        if (!ltag_parse(s->d, (int)s->len, &tmp.t)) return js_throw_err(E_RANGE, "Etiqueta de idioma inválida: %s", s->d);
        /* extensão -u-: ca, hc, kf, kn, co, nu */
        const char *u = strstr(s->d, "-u-");
        if (u) {
            const char *p = u + 3;
            while (*p) {
                char key[4] = {0}, val[16] = {0};
                int k = 0;
                while (*p && *p != '-' && k < 3) key[k++] = lowc(*p++);
                if (*p == '-') p++;
                k = 0;
                while (*p && *p != '-' && k < 15 && !(p[1] == '-' || !p[1] ? false : false)) {
                    if (strlen(key) == 2 && k == 0 && (p[2] == '-' || !p[2]) && p[0] && p[1] && 0) break;
                    val[k++] = lowc(*p++);
                }
                if (*p == '-') p++;
                if (!strcmp(key, "ca")) snprintf(tmp.cal, sizeof tmp.cal, "%s", val);
                else if (!strcmp(key, "hc")) snprintf(tmp.hc, sizeof tmp.hc, "%s", val);
                else if (!strcmp(key, "kf")) snprintf(tmp.kf, sizeof tmp.kf, "%s", val);
                else if (!strcmp(key, "co")) snprintf(tmp.co, sizeof tmp.co, "%s", val);
                else if (!strcmp(key, "nu")) snprintf(tmp.nu, sizeof tmp.nu, "%s", val);
                else if (!strcmp(key, "kn")) tmp.kn = (u8)(!val[0] || !strcmp(val, "true") ? 2 : 1);
            }
        }
    }
    jsv opts = ARG(1);
    if (opts != JS_UNDEF) {
        opts = js_toobj(opts);
        if (opts == JS_EXC) return JS_EXC;
        char b[16];
        int r;
        if ((r = opt_str(opts, "language", b, sizeof b)) < 0) return JS_EXC;
        if (r) { if (strlen(b) < 2 || strlen(b) > 8 || strlen(b) == 4) return js_throw_err(E_RANGE, "language inválido"); for (int i = 0; b[i]; i++) { if (!is_alpha(b[i])) return js_throw_err(E_RANGE, "language inválido"); tmp.t.lang[i] = lowc(b[i]); } tmp.t.lang[strlen(b)] = 0; }
        if ((r = opt_str(opts, "script", b, sizeof b)) < 0) return JS_EXC;
        if (r) { if (strlen(b) != 4) return js_throw_err(E_RANGE, "script inválido"); for (int i = 0; i < 4; i++) tmp.t.script[i] = i ? lowc(b[i]) : upc(b[i]); }
        if ((r = opt_str(opts, "region", b, sizeof b)) < 0) return JS_EXC;
        if (r) { if (strlen(b) != 2 && strlen(b) != 3) return js_throw_err(E_RANGE, "region inválido"); memset(tmp.t.region, 0, 4); for (int i = 0; b[i]; i++) tmp.t.region[i] = upc(b[i]); }
        if ((r = opt_str(opts, "calendar", tmp.cal, sizeof tmp.cal)) < 0) return JS_EXC;
        if ((r = opt_str(opts, "collation", tmp.co, sizeof tmp.co)) < 0) return JS_EXC;
        if ((r = opt_str(opts, "hourCycle", tmp.hc, sizeof tmp.hc)) < 0) return JS_EXC;
        if (r && strcmp(tmp.hc, "h11") && strcmp(tmp.hc, "h12") && strcmp(tmp.hc, "h23") && strcmp(tmp.hc, "h24")) return js_throw_err(E_RANGE, "hourCycle inválido");
        if ((r = opt_str(opts, "caseFirst", tmp.kf, sizeof tmp.kf)) < 0) return JS_EXC;
        int kn = opt_bool(opts, "numeric", -1);
        if (kn == -2) return JS_EXC;
        if (kn >= 0) tmp.kn = (u8)(kn ? 2 : 1);
        if ((r = opt_str(opts, "numberingSystem", tmp.nu, sizeof tmp.nu)) < 0) return JS_EXC;
        snprintf(tmp.t.tag, sizeof tmp.t.tag, "%s%s%s%s%s", tmp.t.lang, tmp.t.script[0] ? "-" : "", tmp.t.script, tmp.t.region[0] ? "-" : "", tmp.t.region);
    }
    *L = tmp;
    return jv_obj(o);
}

static jsstr *loc_string(locobj_t *L) {
    sbuf_t sb = {0};
    sb_puts(&sb, L->t.tag);
    if (L->cal[0] || L->co[0] || L->hc[0] || L->kf[0] || L->kn || L->nu[0]) {
        sb_puts(&sb, "-u");
        if (L->cal[0]) sb_printf(&sb, "-ca-%s", L->cal);
        if (L->co[0]) sb_printf(&sb, "-co-%s", L->co);
        if (L->hc[0]) sb_printf(&sb, "-hc-%s", L->hc);
        if (L->kf[0]) sb_printf(&sb, "-kf-%s", L->kf);
        if (L->kn) sb_puts(&sb, L->kn == 2 ? "-kn" : "-kn-false");
        if (L->nu[0]) sb_printf(&sb, "-nu-%s", L->nu);
    }
    jsstr *s = js_strn(sb.p ? sb.p : "", sb.len);
    sb_free(&sb);
    return s;
}

NATIVE(loc_get) {
    UNUSED_ARGS;
    locobj_t *L = intl_state(thisv, K_LOC, "Intl.Locale");
    if (!L) return JS_EXC;
    switch (self->u.nat.magic) {
    case 0: return jv_str(loc_string(L));
    case 1: return jv_str(js_strz(L->t.tag));
    case 2: return jv_str(js_strz(L->t.lang));
    case 3: return L->t.script[0] ? jv_str(js_strz(L->t.script)) : JS_UNDEF;
    case 4: return L->t.region[0] ? jv_str(js_strz(L->t.region)) : JS_UNDEF;
    case 5: return L->cal[0] ? jv_str(js_strz(L->cal)) : JS_UNDEF;
    case 6: return L->co[0] ? jv_str(js_strz(L->co)) : JS_UNDEF;
    case 7: return L->hc[0] ? jv_str(js_strz(L->hc)) : JS_UNDEF;
    case 8: return L->kf[0] ? jv_str(js_strz(L->kf)) : JS_UNDEF;
    case 9: return L->kn ? jv_bool(L->kn == 2) : JS_FALSE;
    case 10: return L->nu[0] ? jv_str(js_strz(L->nu)) : JS_UNDEF;
    }
    return JS_UNDEF;
}

/* AddLikelySubtags / RemoveLikelySubtags para os idiomas comuns */
static void likely_subtags(const char *lang, const char **script, const char **region) {
    static const char *const tbl[][3] = {
        {"en", "Latn", "US"}, {"pt", "Latn", "BR"}, {"es", "Latn", "ES"}, {"fr", "Latn", "FR"}, {"de", "Latn", "DE"},
        {"it", "Latn", "IT"}, {"ja", "Jpan", "JP"}, {"zh", "Hans", "CN"}, {"ko", "Kore", "KR"}, {"ru", "Cyrl", "RU"},
        {"ar", "Arab", "EG"}, {"hi", "Deva", "IN"}, {"nl", "Latn", "NL"}, {"sv", "Latn", "SE"}, {"pl", "Latn", "PL"},
        {"tr", "Latn", "TR"}, {"he", "Hebr", "IL"}, {"el", "Grek", "GR"}, {"uk", "Cyrl", "UA"}, {"und", "Latn", "US"},
    };
    *script = NULL; *region = NULL;
    for (u32 i = 0; i < sizeof tbl / sizeof tbl[0]; i++) if (!strcmp(tbl[i][0], lang)) { *script = tbl[i][1]; *region = tbl[i][2]; return; }
}

NATIVE(loc_maximize) {
    UNUSED_ARGS;
    locobj_t *L = intl_state(thisv, K_LOC, "Intl.Locale.prototype.maximize");
    if (!L) return JS_EXC;
    locobj_t *N;
    jsobj *o = intl_new(loc_proto, K_LOC, sizeof(locobj_t), (void **)&N);
    if (!o) return JS_EXC;
    locobj_t tmp = *L;
    const char *sc, *rg;
    likely_subtags(tmp.t.lang, &sc, &rg);
    if (sc && !tmp.t.script[0]) snprintf(tmp.t.script, sizeof tmp.t.script, "%s", sc);
    if (rg && !tmp.t.region[0]) snprintf(tmp.t.region, sizeof tmp.t.region, "%s", rg);
    if (!self->u.nat.magic) {
        snprintf(tmp.t.tag, sizeof tmp.t.tag, "%s%s%s%s%s", tmp.t.lang, tmp.t.script[0] ? "-" : "", tmp.t.script, tmp.t.region[0] ? "-" : "", tmp.t.region);
    } else {   /* minimize */
        if (sc && !strcmp(tmp.t.script, sc)) tmp.t.script[0] = 0;
        if (rg && !strcmp(tmp.t.region, rg)) tmp.t.region[0] = 0;
        snprintf(tmp.t.tag, sizeof tmp.t.tag, "%s%s%s%s%s", tmp.t.lang, tmp.t.script[0] ? "-" : "", tmp.t.script, tmp.t.region[0] ? "-" : "", tmp.t.region);
    }
    *N = tmp;
    return jv_obj(o);
}

/* ============================================================ Segmenter */
typedef struct { char locale[48]; u8 gran; } seg_t;   /* 0 grapheme 1 word 2 sentence */
static jsobj *seg_proto, *segs_proto, *segit_proto;

NATIVE(seg_ctor) {
    UNUSED_ARGS;
    if (!(flags & NF_NEW)) return js_throw_err(E_TYPE, "Intl.Segmenter precisa de new");
    seg_t *S;
    jsobj *o = intl_new(seg_proto, K_SEG, sizeof(seg_t), (void **)&S);
    if (!o) return JS_EXC;
    seg_t tmp;
    memset(&tmp, 0, sizeof tmp);
    const loc_t *L;
    if (resolve_locale(ARG(0), tmp.locale, sizeof tmp.locale, &L) < 0) return JS_EXC;
    jsv opts = ARG(1);
    if (opts != JS_UNDEF && !jv_isobj(opts)) return js_throw_err(E_TYPE, "As opções de Segmenter devem ser um objeto");
    int r;
    if ((r = opt_enum(opts, "localeMatcher", "lookup|best fit", 1)) < 0) return JS_EXC;
    if ((r = opt_enum(opts, "granularity", "grapheme|word|sentence", 0)) < 0) return JS_EXC;
    tmp.gran = (u8)r;
    *S = tmp;
    return jv_obj(o);
}

static bool is_extend(u32 c) {
    return is_combining(c) || c == 0x200D || (c >= 0xFE00 && c <= 0xFE0F) || (c >= 0x1F3FB && c <= 0x1F3FF) || (c >= 0xE0020 && c <= 0xE007F);
}
static bool is_word_cp(u32 c) { return is_letter_cp(c) || is_digit_cp(c) || c == '_' || c == '\'' || c == 0x2019; }

/* fim (em bytes) do segmento que começa em i */
static int seg_end(const seg_t *S, const char *s, int n, int i) {
    int j = i;
    u32 c = js_utf8_get(s, n, &j);
    if (S->gran == 0) {
        if (c == '\r' && j < n && s[j] == '\n') return j + 1;
        bool ri = c >= 0x1F1E6 && c <= 0x1F1FF;
        for (;;) {
            if (j >= n) return j;
            int k = j;
            u32 d = js_utf8_get(s, n, &k);
            if (is_extend(d)) { j = k; if (d == 0x200D && k < n) { int q = k; js_utf8_get(s, n, &q); j = q; } continue; }
            if (ri && d >= 0x1F1E6 && d <= 0x1F1FF) { j = k; ri = false; continue; }
            return j;
        }
    }
    if (S->gran == 1) {
        bool w = is_word_cp(c);
        if (!w) {
            if (c == ' ') { while (j < n && s[j] == ' ') j++; }
            else { for (;;) { if (j >= n) break; int k = j; u32 d = js_utf8_get(s, n, &k); if (!is_extend(d)) break; j = k; } }
            return j;
        }
        for (;;) {
            if (j >= n) return j;
            int k = j;
            u32 d = js_utf8_get(s, n, &k);
            if (is_word_cp(d) || is_extend(d)) { j = k; continue; }
            if ((d == '.' || d == ',') && k < n && is_digit_cp((u8)s[k]) && is_digit_cp(c)) { j = k; continue; }
            return j;
        }
    }
    /* frase: até .!? e os espaços que seguem */
    for (;;) {
        if (j >= n) return j;
        if (c == '.' || c == '!' || c == '?' || c == 0x2026) {
            while (j < n && (s[j] == '.' || s[j] == '!' || s[j] == '?' || s[j] == '"' || s[j] == ')')) j++;
            if (j >= n || s[j] == ' ' || s[j] == '\n') { while (j < n && (s[j] == ' ' || s[j] == '\n' || s[j] == '\t')) j++; return j; }
        }
        if (c == '\n') return j;
        c = js_utf8_get(s, n, &j);
    }
}

/* índice em unidades UTF-16 de um deslocamento em bytes */
static int u16_index(const char *s, int byte_off) {
    int i = 0, u = 0;
    while (i < byte_off) { u32 c = js_utf8_get(s, byte_off, &i); u += c >= 0x10000 ? 2 : 1; }
    return u;
}

static jsv seg_data(const seg_t *S, jsstr *str, int b0, int b1) {
    jsobj *o = js_newobj(J.realm->p_object);
    js_defn(o, "segment", jv_str(js_strn(str->d + b0, b1 - b0)), 0);
    js_defn(o, "index", jv_int(u16_index(str->d, b0)), 0);
    js_defn(o, "input", jv_str(str), 0);
    if (S->gran == 1) {
        int j = b0;
        u32 c = js_utf8_get(str->d, b1, &j);
        js_defn(o, "isWordLike", jv_bool(is_word_cp(c)), 0);
    }
    return jv_obj(o);
}

NATIVE(segit_next) {
    UNUSED_ARGS;
    if (!jv_isobj(thisv)) return js_throw_err(E_TYPE, "Iterador de segmentos inválido");
    jsv segv = js_getn(thisv, "__seg"), strv = js_getn(thisv, "__str"), posv = js_getn(thisv, "__pos");
    TRYV(segv); TRYV(strv); TRYV(posv);
    seg_t *S = intl_state(segv, K_SEG, "next");
    if (!S || !jv_isstr(strv)) return JS_EXC;
    jsstr *str = jv_s(strv);
    int pos = (int)jv_n(posv);
    jsobj *res = js_newobj(J.realm->p_object);
    if (pos >= (int)str->len) {
        js_defn(res, "value", JS_UNDEF, 0);
        js_defn(res, "done", JS_TRUE, 0);
        return jv_obj(res);
    }
    int e = seg_end(S, str->d, (int)str->len, pos);
    if (e <= pos) e = pos + 1;
    js_defn(jv_o(thisv), "__pos", jv_int(e), PF_NOENUM);
    js_defn(res, "value", seg_data(S, str, pos, e), 0);
    js_defn(res, "done", JS_FALSE, 0);
    return jv_obj(res);
}

NATIVE(segs_iter) {
    UNUSED_ARGS;
    jsv segv = js_getn(thisv, "__seg"), strv = js_getn(thisv, "__str");
    TRYV(segv); TRYV(strv);
    jsobj *it = js_newobj(segit_proto);
    js_defn(it, "__seg", segv, PF_NOENUM);
    js_defn(it, "__str", strv, PF_NOENUM);
    js_defn(it, "__pos", jv_int(0), PF_NOENUM);
    return jv_obj(it);
}

NATIVE(segs_containing) {
    UNUSED_ARGS;
    jsv segv = js_getn(thisv, "__seg"), strv = js_getn(thisv, "__str");
    TRYV(segv); TRYV(strv);
    seg_t *S = intl_state(segv, K_SEG, "containing");
    if (!S || !jv_isstr(strv)) return JS_EXC;
    jsstr *str = jv_s(strv);
    double idx = js_tonum(ARG(0));
    if (js_pending()) return JS_EXC;
    if (idx != idx) idx = 0;
    idx = m_trunc(idx);
    if (idx < 0 || idx >= str->ulen) return JS_UNDEF;
    int pos = 0, u = 0;
    while (pos < (int)str->len) {
        int e = seg_end(S, str->d, (int)str->len, pos);
        if (e <= pos) e = pos + 1;
        int ue = u + u16_index(str->d + pos, e - pos);
        if (idx < ue) return seg_data(S, str, pos, e);
        pos = e; u = ue;
    }
    return JS_UNDEF;
}

NATIVE(seg_segment) {
    UNUSED_ARGS;
    if (!intl_state(thisv, K_SEG, "Intl.Segmenter.prototype.segment")) return JS_EXC;
    jsstr *s = js_tostr(ARG(0));
    if (!s) return JS_EXC;
    jsobj *o = js_newobj(segs_proto);
    js_defn(o, "__seg", thisv, PF_NOENUM);
    js_defn(o, "__str", jv_str(s), PF_NOENUM);
    return jv_obj(o);
}

NATIVE(seg_resolved) {
    UNUSED_ARGS;
    seg_t *S = intl_state(thisv, K_SEG, "Intl.Segmenter.prototype.resolvedOptions");
    if (!S) return JS_EXC;
    jsobj *o = js_newobj(J.realm->p_object);
    static const char *g[] = {"grapheme", "word", "sentence"};
    put_s(o, "locale", S->locale);
    put_s(o, "granularity", g[S->gran]);
    return jv_obj(o);
}

/* ============================================================ DisplayNames */
typedef struct { const loc_t *L; char locale[48]; u8 type, style, fallback; } dn_t;   /* type 0 language 1 region 2 script 3 currency 4 calendar 5 dateTimeField */
static jsobj *dn_proto;

typedef struct { const char *code, *en, *pt; } name_t;
#include "js_intl_nomes.inc"   /* DN_REG, DN_LANG, DN_SCR: CLDR en/pt (tools/gerar-cldr-nomes.py) */

static const name_t *dn_find(const name_t *t, u32 n, const char *code) {
    for (u32 i = 0; i < n; i++) if (!strcmp(t[i].code, code)) return &t[i];
    return NULL;
}
#define DN_FIND(T, c) dn_find(T, sizeof T / sizeof T[0], c)

NATIVE(dn_ctor) {
    UNUSED_ARGS;
    if (!(flags & NF_NEW)) return js_throw_err(E_TYPE, "Intl.DisplayNames precisa de new");
    dn_t *D;
    jsobj *o = intl_new(dn_proto, K_DN, sizeof(dn_t), (void **)&D);
    if (!o) return JS_EXC;
    dn_t tmp;
    memset(&tmp, 0, sizeof tmp);
    if (resolve_locale(ARG(0), tmp.locale, sizeof tmp.locale, &tmp.L) < 0) return JS_EXC;
    jsv opts = ARG(1);
    if (!jv_isobj(opts)) return js_throw_err(E_TYPE, "Intl.DisplayNames precisa de opções com type");
    int r;
    if ((r = opt_enum(opts, "localeMatcher", "lookup|best fit", 1)) < 0) return JS_EXC;
    if ((r = opt_enum(opts, "style", "narrow|short|long", 2)) < 0) return JS_EXC;
    tmp.style = (u8)r;
    r = opt_enum(opts, "type", "language|region|script|currency|calendar|dateTimeField", -3);
    if (r == -1 || r == -2) return JS_EXC;
    if (r == -3) return js_throw_err(E_TYPE, "Intl.DisplayNames precisa da opção type");
    tmp.type = (u8)r;
    if ((r = opt_enum(opts, "fallback", "code|none", 0)) < 0) return JS_EXC;
    tmp.fallback = (u8)r;
    *D = tmp;
    return jv_obj(o);
}

NATIVE(dn_of) {
    UNUSED_ARGS;
    dn_t *D = intl_state(thisv, K_DN, "Intl.DisplayNames.prototype.of");
    if (!D) return JS_EXC;
    jsstr *s = js_tostr(ARG(0));
    if (!s) return JS_EXC;
    bool pt = !strcmp(D->L->lang, "pt");
    char code[48];
    snprintf(code, sizeof code, "%s", s->d);
    if (D->type == 1) {
        for (char *p = code; *p; p++) *p = upc(*p);
        if (strlen(code) != 2 && strlen(code) != 3) return js_throw_err(E_RANGE, "Código de região inválido");
        const name_t *r = DN_FIND(DN_REG, code);
        if (r) return jv_str(js_strz(pt ? r->pt : r->en));
    } else if (D->type == 0) {
        ltag_t t;
        if (!ltag_parse(s->d, (int)s->len, &t)) return js_throw_err(E_RANGE, "Etiqueta de idioma inválida");
        snprintf(code, sizeof code, "%s", t.tag);
        const name_t *l = DN_FIND(DN_LANG, code);
        if (l) return jv_str(js_strz(pt ? l->pt : l->en));
        /* idioma-região sem nome próprio: "idioma (região)", o padrão de nome de localidade do CLDR */
        char base[16], reg[8] = "";
        const char *dash = strchr(code, '-');
        snprintf(base, sizeof base, "%.*s", dash ? (int)(dash - code) : (int)strlen(code), code);
        for (const char *q = dash; q && *q; q = strchr(q + 1, '-')) {
            int k = 0;
            const char *e = q + 1;
            while (e[k] && e[k] != '-') k++;
            if (k == 2 || (k == 3 && e[0] >= '0' && e[0] <= '9')) { snprintf(reg, sizeof reg, "%.*s", k, e); break; }
        }
        const name_t *lb = DN_FIND(DN_LANG, base), *rr = reg[0] ? DN_FIND(DN_REG, reg) : NULL;
        if (lb && rr) {
            char out[160];
            snprintf(out, sizeof out, "%s (%s)", pt ? lb->pt : lb->en, pt ? rr->pt : rr->en);
            return jv_str(js_strz(out));
        }
        if (lb && !dash) return jv_str(js_strz(pt ? lb->pt : lb->en));
    } else if (D->type == 2) {
        if (strlen(code) != 4) return js_throw_err(E_RANGE, "Código de escrita inválido");
        code[0] = upc(code[0]);
        for (int i = 1; i < 4; i++) code[i] = code[i] >= 'A' && code[i] <= 'Z' ? (char)(code[i] + 32) : code[i];
        const name_t *e = DN_FIND(DN_SCR, code);
        if (e) return jv_str(js_strz(pt ? e->pt : e->en));
    } else if (D->type == 3) {
        if (!cur_ok(code)) return js_throw_err(E_RANGE, "Código de moeda inválido");
        for (char *p = code; *p; p++) *p = upc(*p);
        const cur_t *c = cur_find(code);
        if (c) return jv_str(js_strz(pt ? c->pt1 : c->en1));
    }
    return D->fallback ? JS_UNDEF : jv_str(js_strz(code));
}

NATIVE(dn_resolved) {
    UNUSED_ARGS;
    dn_t *D = intl_state(thisv, K_DN, "Intl.DisplayNames.prototype.resolvedOptions");
    if (!D) return JS_EXC;
    jsobj *o = js_newobj(J.realm->p_object);
    static const char *ty[] = {"language", "region", "script", "currency", "calendar", "dateTimeField"};
    static const char *st[] = {"narrow", "short", "long"};
    put_s(o, "locale", D->locale);
    put_s(o, "style", st[D->style]);
    put_s(o, "type", ty[D->type]);
    put_s(o, "fallback", D->fallback ? "none" : "code");
    if (D->type == 0) put_s(o, "languageDisplay", "dialect");
    return jv_obj(o);
}

/* ============================================================ Intl: funções e registro */
NATIVE(intl_canonical) {
    UNUSED_ARGS;
    ltag_t ts[32];
    int n = locale_list(ARG(0), ts, 32);
    if (n < 0) return JS_EXC;
    jsobj *a = js_newarr(0);
    for (int i = 0; i < n; i++) js_arr_push(a, jv_str(js_strz(ts[i].tag)));
    return jv_obj(a);
}

NATIVE(intl_supported) {
    UNUSED_ARGS;
    jsstr *k = js_tostr(ARG(0));
    if (!k) return JS_EXC;
    const char *v;
    if (!strcmp(k->d, "calendar")) v = "gregory";
    else if (!strcmp(k->d, "collation")) v = "default";
    else if (!strcmp(k->d, "currency")) v = "ARS,AUD,BHD,BRL,CAD,CHF,CLP,CNY,COP,EUR,GBP,INR,JPY,KRW,KWD,MXN,PYG,USD,UYU";
    else if (!strcmp(k->d, "numberingSystem")) v = "latn";
    else if (!strcmp(k->d, "timeZone")) v = NULL;
    else if (!strcmp(k->d, "unit")) v = NULL;
    else return js_throw_err(E_RANGE, "Chave inválida para supportedValuesOf: %s", k->d);
    if (v) return csv_array(v);
    jsobj *a = js_newarr(0);
    if (!strcmp(k->d, "unit")) for (u32 i = 0; i < sizeof UNITS / sizeof UNITS[0]; i++) js_arr_push(a, jv_str(js_strz(UNITS[i].id)));
    else for (u32 i = 0; i < sizeof TZS / sizeof TZS[0]; i++) if (strcmp(TZS[i].name, "Asia/Calcutta") && strcmp(TZS[i].name, "America/Buenos_Aires") && strcmp(TZS[i].name, "Europe/Kyiv")) js_arr_push(a, jv_str(js_strz(TZS[i].name)));
    return jv_obj(a);
}

/* supportedLocalesOf de cada construtor */
NATIVE(intl_supported_locales) {
    UNUSED_ARGS;
    ltag_t ts[32];
    int n = locale_list(ARG(0), ts, 32);
    if (n < 0) return JS_EXC;
    if (ARG(1) != JS_UNDEF) { jsv o = js_toobj(ARG(1)); if (o == JS_EXC) return JS_EXC; if (opt_enum(o, "localeMatcher", "lookup|best fit", 1) < 0) return JS_EXC; }
    jsobj *a = js_newarr(0);
    for (int i = 0; i < n; i++) if (loc_find(ts[i].lang, ts[i].region)) js_arr_push(a, jv_str(js_strz(ts[i].tag)));
    return jv_obj(a);
}

static void def_getter(jsobj *proto, const char *name, jsnative fn, int magic) {
    char nm[48];
    snprintf(nm, sizeof nm, "get %s", name);
    js_defaccessor(proto, js_intern(name, -1), jv_obj(js_newnative(fn, nm, 0, magic)), JS_HOLE, PF_NOENUM);
}

static jsobj *make_ctor(jsobj *intl, const char *name, jsnative ctor, int nargs, jsobj **proto_out, const char *tag) {
    jsobj *proto = js_newobj(J.realm->p_object);
    jsobj *c = js_newctor(ctor, name, nargs, proto);
    js_defn(intl, name, jv_obj(c), PF_NOENUM);
    js_defnative(c, "supportedLocalesOf", intl_supported_locales, 1, 0);
    js_defprop(proto, A[A_sym_toStringTag], jv_str(js_strz(tag)), PF_NOENUM | PF_RO);
    *proto_out = proto;
    return c;
}

void js_intl_init(jsrealm *r, jsobj *g) {
    jsobj *intl = js_newobj(r->p_object);
    js_defn(g, "Intl", jv_obj(intl), PF_NOENUM);
    js_defprop(intl, A[A_sym_toStringTag], jv_str(js_strz("Intl")), PF_NOENUM | PF_RO);
    js_defnative(intl, "getCanonicalLocales", intl_canonical, 1, 0);
    js_defnative(intl, "supportedValuesOf", intl_supported, 1, 0);

    make_ctor(intl, "NumberFormat", nf_ctor, 0, &nf_proto, "Intl.NumberFormat");
    def_getter(nf_proto, "format", nf_format_get, 0);
    js_defnative(nf_proto, "formatToParts", nf_format_parts, 1, 0);
    js_defnative(nf_proto, "formatRange", nf_format_range, 2, 0);
    js_defnative(nf_proto, "resolvedOptions", nf_resolved, 0, 0);

    make_ctor(intl, "DateTimeFormat", dtf_ctor, 0, &dtf_proto, "Intl.DateTimeFormat");
    def_getter(dtf_proto, "format", dtf_format_get, 0);
    js_defnative(dtf_proto, "formatToParts", dtf_format_parts, 1, 0);
    js_defnative(dtf_proto, "formatRange", dtf_format_range, 2, 0);
    js_defnative(dtf_proto, "resolvedOptions", dtf_resolved, 0, 0);

    make_ctor(intl, "Collator", coll_ctor, 0, &coll_proto, "Intl.Collator");
    def_getter(coll_proto, "compare", coll_compare_get, 0);
    js_defnative(coll_proto, "resolvedOptions", coll_resolved, 0, 0);

    make_ctor(intl, "PluralRules", pr_ctor, 0, &pr_proto, "Intl.PluralRules");
    js_defnative(pr_proto, "select", pr_select, 1, 0);
    js_defnative(pr_proto, "selectRange", pr_select_range, 2, 0);
    js_defnative(pr_proto, "resolvedOptions", pr_resolved, 0, 0);

    make_ctor(intl, "RelativeTimeFormat", rtf_ctor, 0, &rtf_proto, "Intl.RelativeTimeFormat");
    js_defnative(rtf_proto, "format", rtf_format, 2, 0);
    js_defnative(rtf_proto, "formatToParts", rtf_format_parts, 2, 0);
    js_defnative(rtf_proto, "resolvedOptions", rtf_resolved, 0, 0);

    make_ctor(intl, "ListFormat", lf_ctor, 0, &lf_proto, "Intl.ListFormat");
    js_defnative(lf_proto, "format", lf_format, 1, 0);
    js_defnative(lf_proto, "formatToParts", lf_format_parts, 1, 0);
    js_defnative(lf_proto, "resolvedOptions", lf_resolved, 0, 0);

    make_ctor(intl, "Locale", loc_ctor, 1, &loc_proto, "Intl.Locale");
    js_defnative(loc_proto, "toString", loc_get, 0, 0);
    js_defnative(loc_proto, "maximize", loc_maximize, 0, 0);
    js_defnative(loc_proto, "minimize", loc_maximize, 0, 1);
    static const char *lg[] = {"baseName", "language", "script", "region", "calendar", "collation", "hourCycle", "caseFirst", "numeric", "numberingSystem"};
    for (int i = 0; i < 10; i++) def_getter(loc_proto, lg[i], loc_get, i + 1);

    make_ctor(intl, "Segmenter", seg_ctor, 0, &seg_proto, "Intl.Segmenter");
    js_defnative(seg_proto, "segment", seg_segment, 1, 0);
    js_defnative(seg_proto, "resolvedOptions", seg_resolved, 0, 0);
    segs_proto = js_newobj(r->p_object);
    js_defnative(segs_proto, "containing", segs_containing, 1, 0);
    js_defprop(segs_proto, A[A_sym_iterator], jv_obj(js_newnative(segs_iter, "[Symbol.iterator]", 0, 0)), PF_NOENUM);
    segit_proto = js_newobj(r->p_iter ? r->p_iter : r->p_object);
    js_defnative(segit_proto, "next", segit_next, 0, 0);
    js_defprop(segit_proto, A[A_sym_toStringTag], jv_str(js_strz("Segmenter String Iterator")), PF_NOENUM | PF_RO);

    make_ctor(intl, "DisplayNames", dn_ctor, 2, &dn_proto, "Intl.DisplayNames");
    js_defnative(dn_proto, "of", dn_of, 1, 0);
    js_defnative(dn_proto, "resolvedOptions", dn_resolved, 0, 0);

    /* toLocale*String por cima do Intl (ECMA-402 cap. 19-20) */
    js_defnative(r->p_number, "toLocaleString", num_tolocale, 0, 0);
    js_defnative(r->p_string, "localeCompare", str_localecompare, 1, 0);
    jsobj *dp = r->p_date;
    js_defnative(dp, "toLocaleString", date_tolocale, 0, 0);
    js_defnative(dp, "toLocaleDateString", date_tolocale, 0, 1);
    js_defnative(dp, "toLocaleTimeString", date_tolocale, 0, 2);
}
