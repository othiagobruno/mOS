/*
 * mOS libSystem — Intents (onda 5): as classes que o Intents.framework exporta sem header.
 *
 * São três famílias, todas de dados:
 *  - as fachadas (INAlarm, INTimer, INCalendarEvent, INHomeFilter, INCodableEnum, INIntentDescriptor...), as intenções
 *    e respostas que não estão nos headers do macOS (INCreateAlarmIntent, INAddCallParticipantIntentResponse...) e os
 *    seus resultados de resolução;
 *  - as mensagens de protobuf (_INPB*), subclasses de PBCodable: campo com has, campo repetido (NSArray ou int32[]),
 *    enum com nome (fooAsString: / StringAsFoo:), dictionaryRepresentation, cópia, igualdade e NSSecureCoding;
 *  - as classes auxiliares com estado (descritores, metadados de atributo, ações de encaminhamento...).
 *
 * Não há header: a tabela intents_onda5_tab.inc é gerada dos metadados que o runtime do macOS publica (nome da
 * classe, superclasse, propriedades com os atributos de tipo/readonly/copy/getter/setter, seletores de init e de
 * fábrica com a codificação de tipos). Os nomes dos enums de protobuf foram medidos chamando fooAsString: no host. O
 * gerador não faz parte do build.
 *
 * O comportamento, igual para todas:
 *  - o init grava cada argumento na propriedade que o seletor nomeia (initWithIdentifier:dateTime: -> identifier,
 *    dateTime; "isMe:" -> a propriedade com getter isMe); o que é cópia (NSString, coleções) é copiado;
 *  - a fábrica de um resultado de resolução guarda o tipo ("success", "disambiguation"...) em _kind e o valor na chave
 *    do seletor (successWithResolvedAlarm: -> resolvedAlarm), como intents_classes.c;
 *  - o getter devolve o que foi gravado, com o tipo da propriedade; o que não foi gravado é nil/0;
 *  - no protobuf, hasFoo de um objeto diz se ele está presente; o de um escalar é um bit que o setter liga e setHasFoo:
 *    muda; fooCount, addFoo:, clearFoos, fooAtIndex: e setFoo:count: (int32[]) mexem no campo repetido.
 * As propriedades moram no mesmo dicionário do objeto que as superclasses de fw_intents_auth.c usam (cx_pb_bag).
 *
 * O que fica de fora: readFrom:/writeTo:/data/initWithData: do PBCodable (o formato de fio de cada mensagem não é
 * público), os transformadores de slot (INIntent*SlotValueTransformer) e os serviços sem estado (XPC, daemons).
 */
#include "foundation.h"
#include "libc.h"

id objc_autorelease(id o);
id objc_retain(id o);
void objc_release(id o);
const char *sel_getName(SEL s);
void _Block_release(const void *b);
id cx_pb_bag(id o);
void *objc_getProtocol(const char *name);
BOOL class_addProtocol(cx_class_t *c, void *p);

static id cls(const char *n) { return (id)cx_class_named(n); }

typedef union { id o; long q; int i; BOOL b; double d; float f; } p5_arg_t;
/* kind: o q i B d f (getter) / O C M K Q I b D G (setter) / P presença, F bit has, H setHas, N contagem, A int32[],
 * a/w/x campo repetido de objetos (add, atIndex, clear), n/r de escalares em NSNumber (flag = tipo), y/z/S de int32,
 * e/E enum <-> texto, T init, U fábrica */
typedef struct { const char *sel, *cls, *key, *types; void *imp; int aux; char kind, flag; } p5_meth_t;
/* dkey: nome no dicionário, se outro; oneof: o número do caso, se o campo é de um oneof (kind 'W': o campo whichFoo) */
typedef struct { const char *name; char kind; int en, hasflag; const char *dkey; int oneof; } p5_field_t;
typedef struct { int v, s; } p5_ev_t;
typedef struct { const p5_ev_t *v; int n, unk; } p5_enum_t;
typedef struct { cx_class_t *c, *m; const char *name, *super; const p5_meth_t *meths; const p5_field_t *fields; char pb, secure, copy; } p5_class_t;

static id p5_init(id s, SEL c, p5_arg_t *v, int n);
static id p5_new(id k, SEL c, p5_arg_t *v, int n);
#include "intents_onda5_tab.inc"

/* ---------------------------------------------------------------- busca do método e armazenamento */
static const char *bare(const char *s) { return *s == '+' ? s + 1 : s; }
static const p5_meth_t *p5_find(cx_class_t *k, const char *sel, int meta) {
    size_t n = sizeof P5_IDX / sizeof P5_IDX[0], lo = 0, hi = n;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if (strcmp(bare(P5_IDX[mid]->sel), sel) < 0) lo = mid + 1; else hi = mid;
    }
    for (cx_class_t *w = k; w; w = w->super) {
        const char *wn = cx_class_name(w);
        if (!wn) continue;
        for (size_t i = lo; i < n && !strcmp(bare(P5_IDX[i]->sel), sel); i++)
            if ((P5_IDX[i]->sel[0] == '+') == meta && !strcmp(P5_IDX[i]->cls, wn)) return P5_IDX[i];
    }
    return 0;
}
static const p5_meth_t *me(id s, SEL c) { return s ? p5_find(object_getClass(s), sel_getName(c), 0) : 0; }
static id get(id o, const char *key) { return MSG(id, cx_pb_bag(o), "objectForKey:", cx_str(key)); }
static void put(id o, const char *key, id v) {
    if (v) MSG(void, cx_pb_bag(o), "setObject:forKey:", v, cx_str(key));
    else MSG(void, cx_pb_bag(o), "removeObjectForKey:", cx_str(key));
}
static void flag_key(const char *key, char *out, size_t cap) { snprintf(out, cap, "_has.%s", key); }
static void set_flag(id o, const char *key, BOOL on) {
    char k[160];
    flag_key(key, k, sizeof k);
    put(o, k, on ? cx_num_i(1) : 0);
}
static BOOL get_flag(id o, const char *key) { char k[160]; flag_key(key, k, sizeof k); return get(o, k) != 0; }
static id num_b(BOOL b) { return MSG(id, cls("NSNumber"), "numberWithBool:", b); }

/* ---------------------------------------------------------------- acessores */
static id g_o(id s, SEL c) { const p5_meth_t *e = me(s, c); return e ? get(s, e->key) : 0; }
static long g_q(id s, SEL c) { id v = g_o(s, c); return v ? MSG0(long, v, "longValue") : 0; }
static int g_i(id s, SEL c) { id v = g_o(s, c); return v ? MSG0(int, v, "intValue") : 0; }
static BOOL g_B(id s, SEL c) { id v = g_o(s, c); return v && MSG0(BOOL, v, "boolValue"); }
static double g_d(id s, SEL c) { id v = g_o(s, c); return v ? MSG0(double, v, "doubleValue") : 0; }
static float g_f(id s, SEL c) { id v = g_o(s, c); return v ? MSG0(float, v, "floatValue") : 0; }
static cx_class_t *g_pbc;                                         /* PBCodable */
static const p5_class_t *find_class(cx_class_t *k);
/* oneof: gravar um caso apaga os outros e põe o número dele em whichFoo; gravar nil no caso atual zera whichFoo */
static void oneof_set(id s, const char *key, id v) {
    const p5_class_t *t = find_class(object_getClass(s));
    const p5_field_t *me_f = 0, *w = 0;
    for (const p5_field_t *f = t ? t->fields : 0; f && f->name; f++) {
        if (f->kind == 'W') w = f;
        else if (f->oneof && !strcmp(f->name, key)) me_f = f;
    }
    if (!me_f || !w) return;
    if (!v) {
        id cur = get(s, w->name);
        if (cur && MSG0(long, cur, "longValue") == me_f->oneof) put(s, w->name, 0);
        return;
    }
    for (const p5_field_t *f = t->fields; f->name; f++)
        if (f->oneof && f != me_f) { put(s, f->name, 0); set_flag(s, f->name, NO); }
    put(s, w->name, cx_num_i(me_f->oneof));
}
static void store(id s, SEL c, id v) {
    const p5_meth_t *e = me(s, c);
    if (!e) return;
    put(s, e->key, v);
    if (e->flag) set_flag(s, e->key, YES);                       /* escalar de protobuf: o setter liga o has */
    if (g_pbc && cx_is_subclass(object_getClass(s), g_pbc)) oneof_set(s, e->key, v);
}
static void s_O(id s, SEL c, id v) { store(s, c, v); }
static void s_C(id s, SEL c, id v) { id cp = v ? MSG0(id, v, "copy") : 0; store(s, c, cp); if (cp) objc_release(cp); }
static void s_M(id s, SEL c, id v) { store(s, c, v ? MSG(id, cls("NSMutableArray"), "arrayWithArray:", v) : 0); }
static void s_K(id s, SEL c, void *b) { id cp = b ? (id)_Block_copy(b) : 0; store(s, c, cp); if (cp) _Block_release(cp); }
static void s_Q(id s, SEL c, long v) { store(s, c, cx_num_i(v)); }
static void s_I(id s, SEL c, int v) { store(s, c, cx_num_i(v)); }
static void s_b(id s, SEL c, BOOL v) { store(s, c, num_b(v)); }
static void s_D(id s, SEL c, double v) { store(s, c, cx_num_d(v)); }
static void s_G(id s, SEL c, float v) { store(s, c, cx_num_d((double)v)); }

/* protobuf: presença, bit de has, contagem */
static BOOL g_P(id s, SEL c) {
    const p5_meth_t *e = me(s, c);
    if (!e) return NO;
    return get(s, e->key) != 0;
}
static BOOL g_F(id s, SEL c) { const p5_meth_t *e = me(s, c); return e && get_flag(s, e->key); }
static void s_H(id s, SEL c, BOOL on) { const p5_meth_t *e = me(s, c); if (e) set_flag(s, e->key, on); }
static BOOL is_kind(id v, const char *cn) { cx_class_t *b = cx_class_named(cn); return v && b && cx_is_subclass(object_getClass(v), b); }
static u64 g_N(id s, SEL c) {
    const p5_meth_t *e = me(s, c);
    id v = e ? get(s, e->key) : 0;
    if (!v) return 0;
    if (is_kind(v, "NSData")) return MSG0(u64, v, "length") / 4;
    return MSG0(u64, v, "count");
}
/* campo repetido de objetos */
static id arr_of(id s, const char *key, int make) {
    id a = get(s, key);
    if (!a && make) { a = MSG0(id, cls("NSMutableArray"), "array"); put(s, key, a); }
    return a;
}
static void m_add(id s, SEL c, id v) { const p5_meth_t *e = me(s, c); if (e && v) MSG(void, arr_of(s, e->key, 1), "addObject:", v); }
static void m_clear(id s, SEL c) {
    const p5_meth_t *e = me(s, c);
    if (!e) return;
    id v = get(s, e->key);
    if (v && is_kind(v, "NSMutableData")) MSG(void, v, "setLength:", (u64)0);
    else if (v) MSG0(void, v, "removeAllObjects");
}
static id m_at(id s, SEL c, u64 i) {
    const p5_meth_t *e = me(s, c);
    id a = e ? get(s, e->key) : 0;
    return a && i < MSG0(u64, a, "count") ? MSG(id, a, "objectAtIndex:", i) : 0;
}
/* campo repetido de escalares guardados como NSNumber num NSArray (addFooLong:, fooLongAtIndex:) */
static void n_add(id s, SEL c, id num) { const p5_meth_t *e = me(s, c); if (e) MSG(void, arr_of(s, e->key, 1), "addObject:", num); }
static void n_i(id s, SEL c, int v) { n_add(s, c, cx_num_i(v)); }
static void n_q(id s, SEL c, long v) { n_add(s, c, cx_num_i(v)); }
static void n_B(id s, SEL c, BOOL v) { n_add(s, c, num_b(v)); }
static void n_d(id s, SEL c, double v) { n_add(s, c, cx_num_d(v)); }
static int r_i(id s, SEL c, u64 i) { id v = m_at(s, c, i); return v ? MSG0(int, v, "intValue") : 0; }
static long r_q(id s, SEL c, u64 i) { id v = m_at(s, c, i); return v ? MSG0(long, v, "longValue") : 0; }
static BOOL r_B(id s, SEL c, u64 i) { id v = m_at(s, c, i); return v && MSG0(BOOL, v, "boolValue"); }
static double r_d(id s, SEL c, u64 i) { id v = m_at(s, c, i); return v ? MSG0(double, v, "doubleValue") : 0; }
/* campo repetido de int32 (enum ou número): um NSMutableData com os valores */
static id ints_of(id s, const char *key, int make) {
    id d = get(s, key);
    if (!d && make) { d = MSG0(id, cls("NSMutableData"), "data"); put(s, key, d); }
    return d;
}
static int *g_A(id s, SEL c) {
    const p5_meth_t *e = me(s, c);
    id d = e ? ints_of(s, e->key, 0) : 0;
    return d && MSG0(u64, d, "length") ? MSG0(int *, d, "mutableBytes") : 0;
}
static void m_addi(id s, SEL c, int v) { const p5_meth_t *e = me(s, c); if (e) MSG(void, ints_of(s, e->key, 1), "appendBytes:length:", (const void *)&v, (u64)4); }
static int m_ati(id s, SEL c, u64 i) {
    const p5_meth_t *e = me(s, c);
    id d = e ? ints_of(s, e->key, 0) : 0;
    if (!d || i >= MSG0(u64, d, "length") / 4) return 0;
    return ((const int *)MSG0(const void *, d, "bytes"))[i];
}
static void m_seti(id s, SEL c, const int *v, u64 n) {
    const p5_meth_t *e = me(s, c);
    if (!e) return;
    id d = ints_of(s, e->key, 1);
    MSG(void, d, "setLength:", (u64)0);
    if (v && n) MSG(void, d, "appendBytes:length:", (const void *)v, n * 4);
}
/* enum <-> texto do protobuf ("WEDNESDAY"); valor sem nome: "(unknown: N)" */
static id enum_name(int en, int v) {
    if (en < 0) return cx_num_i(v);
    const p5_enum_t *t = &P5_ENUM[en];
    for (int i = 0; i < t->n; i++) if (t->v[i].v == v && t->v[i].s >= 0) return cx_str(P5_ES[t->v[i].s]);
    char b[40];
    snprintf(b, sizeof b, "(unknown: %i)", v);
    return cx_str(b);
}
static id m_as(id s, SEL c, int v) { const p5_meth_t *e = me(s, c); return e ? enum_name(e->aux, v) : 0; }
static int m_sas(id s, SEL c, id str) {
    const p5_meth_t *e = me(s, c);
    if (!e) return 0;
    const p5_enum_t *t = &P5_ENUM[e->aux];
    const char *cs = str && cx_is_str(str) ? cx_cstr(str) : 0;
    for (int i = 0; cs && i < t->n; i++) if (t->v[i].s >= 0 && !strcmp(P5_ES[t->v[i].s], cs)) return t->v[i].v;
    return t->unk;
}

/* ---------------------------------------------------------------- inits e fábricas */
static int is_copyable(id v) {
    static const char *const kinds[] = {"NSString", "NSArray", "NSDictionary", "NSSet", "NSData", "NSAttributedString", "NSOrderedSet", 0};
    for (int i = 0; kinds[i]; i++) if (is_kind(v, kinds[i])) return 1;
    return 0;
}
static void restore(id o, id d, int pb);
/* a lista de chaves do init: um trecho por argumento, separado por vírgula; "a|b" grava o argumento nas duas
 * propriedades; "<copy" copia as propriedades do objeto recebido; os trechos "=prop:t:valor" depois dos argumentos são
 * os escalares que o init sempre põe (medidos no host: INHomeAttributeValue initWithLimitValue: deixa type = 5) */
static const char *next_seg(const char *k, char *out, size_t cap) {
    size_t m = 0;
    while (*k && *k != ',') { if (m + 1 < cap) out[m++] = *k; k++; }
    out[m] = 0;
    return *k == ',' ? k + 1 : k;
}
static void put_all(id o, const char *seg, id val) {
    char key[96];
    while (*seg) {
        size_t m = 0;
        while (*seg && *seg != '|') { if (m + 1 < sizeof key) key[m++] = *seg; seg++; }
        key[m] = 0;
        if (*seg == '|') seg++;
        if (m) put(o, key, val);
    }
}
static void put_const(id o, const char *seg) {
    char key[96];
    size_t m = 0;
    seg++;                                                       /* '=' */
    while (*seg && *seg != ':') { if (m + 1 < sizeof key) key[m++] = *seg; seg++; }
    key[m] = 0;
    if (*seg != ':' || !seg[1] || seg[2] != ':') return;
    char t = seg[1];
    const char *num = seg + 3;
    if (t == 'd') put(o, key, cx_num_d(strtod(num, 0)));
    else if (t == 'B') put(o, key, num_b(strtol(num, 0, 10) != 0));
    else put(o, key, cx_num_i(strtol(num, 0, 10)));
}
static void store_args(id o, const p5_meth_t *e, p5_arg_t *v, int n) {
    const char *k = e->key;
    char seg[256];
    for (int i = 0; i < n && e->types[i]; i++) {
        k = next_seg(k, seg, sizeof seg);
        if (!strcmp(seg, "<copy")) { if (v[i].o) restore(o, cx_pb_bag(v[i].o), 0); continue; }
        id val = 0;
        int owned = 0;
        switch (e->types[i]) {
        case 'o': val = v[i].o; if (val && is_copyable(val)) { val = MSG0(id, val, "copy"); owned = 1; } break;
        case 'k': if (v[i].o) { val = (id)_Block_copy(v[i].o); owned = 2; } break;
        case 'q': val = cx_num_i(v[i].q); break;
        case 'i': val = cx_num_i(v[i].i); break;
        case 'B': val = num_b(v[i].b); break;
        case 'd': val = cx_num_d(v[i].d); break;
        case 'f': val = cx_num_d((double)v[i].f); break;
        }
        put_all(o, seg, val);
        if (owned == 1) objc_release(val);
        else if (owned == 2) _Block_release(val);
    }
    while (*k) {
        k = next_seg(k, seg, sizeof seg);
        if (seg[0] == '=') put_const(o, seg);
    }
}
static id p5_init(id s, SEL c, p5_arg_t *v, int n) {
    if (!s) return 0;
    const p5_meth_t *e = p5_find(object_getClass(s), sel_getName(c), 0);
    if (e) store_args(s, e, v, n);
    return s;
}
static id p5_new(id k, SEL c, p5_arg_t *v, int n) {
    id o = MSG0(id, MSG0(id, k, "alloc"), "init");
    if (!o) return 0;
    const char *sel = sel_getName(c);
    char kind[64];                                               /* "successWithResolvedAlarm:" -> success */
    size_t i = 0;
    while (sel[i] && sel[i] != ':' && i + 1 < sizeof kind && strncmp(sel + i, "With", 4) && strncmp(sel + i, "For", 3)) { kind[i] = sel[i]; i++; }
    kind[i] = 0;
    put(o, "_kind", cx_str(kind));
    const p5_meth_t *e = p5_find((cx_class_t *)k, sel, 1);
    if (e) store_args(o, e, v, n);
    return objc_autorelease(o);
}

/* ---------------------------------------------------------------- cópia, igualdade, codificação */
static int is_pb(id o) { return g_pbc && o && cx_is_subclass(object_getClass(o), g_pbc); }
/* valor para a cópia: no protobuf, coleções mutáveis próprias e mensagens copiadas (cópia profunda, como o gerado) */
static id dup_val(id v, int pb) {
    if (!pb || !v) return v;
    if (is_kind(v, "NSData")) return MSG(id, cls("NSMutableData"), "dataWithData:", v);
    if (is_kind(v, "NSArray")) {
        id a = MSG0(id, cls("NSMutableArray"), "array");
        u64 n = MSG0(u64, v, "count");
        for (u64 i = 0; i < n; i++) {
            id x = MSG(id, v, "objectAtIndex:", i);
            if (is_pb(x)) { id cp = MSG0(id, x, "copy"); MSG(void, a, "addObject:", cp); objc_release(cp); }
            else MSG(void, a, "addObject:", x);
        }
        return a;
    }
    if (is_pb(v)) return objc_autorelease(MSG0(id, v, "copy"));
    return v;
}
static void restore(id o, id d, int pb) {
    if (!d || !is_kind(d, "NSDictionary")) return;
    id keys = MSG0(id, d, "allKeys");
    u64 n = MSG0(u64, keys, "count");
    for (u64 i = 0; i < n; i++) {
        id k = MSG(id, keys, "objectAtIndex:", i);
        if (cx_is_str(k)) put(o, cx_cstr(k), dup_val(MSG(id, d, "objectForKey:", k), pb));
    }
}
static id d_copy(id s, SEL c, void *zone) {
    (void)c; (void)zone;
    id n = MSG0(id, MSG0(id, (id)object_getClass(s), "alloc"), "init");
    if (n) restore(n, cx_pb_bag(s), is_pb(s));
    return n;
}
static BOOL d_equal(id s, SEL c, id o) {
    (void)c;
    if (s == o) return YES;
    if (!o || object_getClass(o) != object_getClass(s)) return NO;
    return MSG(BOOL, cx_pb_bag(s), "isEqual:", cx_pb_bag(o));
}
static u64 d_hash(id s, SEL c) {
    (void)c;
    id d = cx_pb_bag(s);
    u64 h = (u64)object_getClass(s) * 31u + MSG0(u64, d, "count");
    id keys = MSG0(id, d, "allKeys");
    u64 n = MSG0(u64, keys, "count");
    for (u64 i = 0; i < n; i++) h ^= MSG0(u64, MSG(id, keys, "objectAtIndex:", i), "hash");
    return h;
}
#define CODER_KEY "mOS.propriedades"
static void d_encode(id s, SEL c, id coder) { (void)c; if (coder) MSG(void, coder, "encodeObject:forKey:", cx_pb_bag(s), cx_str(CODER_KEY)); }
static id d_decode(id s, SEL c, id coder) {
    (void)c;
    if (s && coder) restore(s, MSG(id, coder, "decodeObjectForKey:", cx_str(CODER_KEY)), is_pb(s));
    return s;
}
static BOOL d_secure(id k, SEL c) { (void)k; (void)c; return YES; }

/* dictionaryRepresentation de uma mensagem: os campos presentes, com as mensagens aninhadas em dicionário e os enums
 * pelo nome. A chave é o nome do campo na mensagem: o da propriedade, ou o medido no host quando é outro ("app_id",
 * "_launchId", "activity" de um campo repetido) */
static const p5_class_t *find_class(cx_class_t *k) {
    for (cx_class_t *w = k; w; w = w->super) {
        const char *wn = cx_class_name(w);
        for (size_t i = 0; wn && i < sizeof P5_TAB / sizeof P5_TAB[0]; i++) if (!strcmp(P5_TAB[i].name, wn)) return &P5_TAB[i];
    }
    return 0;
}
static id rep_val(id v) {
    if (is_pb(v)) return MSG0(id, v, "dictionaryRepresentation");
    if (is_kind(v, "NSArray")) {
        id a = MSG0(id, cls("NSMutableArray"), "array");
        u64 n = MSG0(u64, v, "count");
        for (u64 i = 0; i < n; i++) {
            id x = MSG(id, v, "objectAtIndex:", i);
            MSG(void, a, "addObject:", rep_val(x));
        }
        return a;
    }
    return v;
}
static id pb_dict(id s, SEL c) {
    (void)c;
    id out = MSG0(id, cls("NSMutableDictionary"), "dictionary");
    const p5_class_t *t = find_class(object_getClass(s));
    for (const p5_field_t *f = t ? t->fields : 0; f && f->name; f++) {
        if (f->kind == 'W') continue;
        id v = get(s, f->name);
        if (!v) continue;
        if (f->hasflag && !get_flag(s, f->name)) continue;
        id r = 0;
        if (f->kind == 'A') {
            u64 n = MSG0(u64, v, "length") / 4;
            if (!n) continue;
            const int *p = MSG0(const int *, v, "bytes");
            r = MSG0(id, cls("NSMutableArray"), "array");
            for (u64 i = 0; i < n; i++) MSG(void, r, "addObject:", enum_name(f->en, p[i]));
        } else if (f->en >= 0) {
            r = enum_name(f->en, MSG0(int, v, "intValue"));
        } else if (is_kind(v, "NSArray")) {
            if (!MSG0(u64, v, "count")) continue;
            r = rep_val(v);
        } else r = rep_val(v);
        if (r) MSG(void, out, "setObject:forKey:", r, cx_str(f->dkey ? f->dkey : f->name));
    }
    return out;
}

/* ---------------------------------------------------------------- registro */
static void *imp_of(char k, char t) {
    if (k == 'n') return t == 'i' ? (void *)n_i : t == 'q' ? (void *)n_q : t == 'B' ? (void *)n_B : t == 'd' ? (void *)n_d : 0;
    if (k == 'r') return t == 'i' ? (void *)r_i : t == 'q' ? (void *)r_q : t == 'B' ? (void *)r_B : t == 'd' ? (void *)r_d : 0;
    switch (k) {
    case 'o': return (void *)g_o;  case 'q': return (void *)g_q;  case 'i': return (void *)g_i;  case 'B': return (void *)g_B;
    case 'd': return (void *)g_d;  case 'f': return (void *)g_f;
    case 'O': return (void *)s_O;  case 'C': return (void *)s_C;  case 'M': return (void *)s_M;  case 'K': return (void *)s_K;
    case 'Q': return (void *)s_Q;  case 'I': return (void *)s_I;  case 'b': return (void *)s_b;  case 'D': return (void *)s_D;
    case 'G': return (void *)s_G;
    case 'P': return (void *)g_P;  case 'F': return (void *)g_F;  case 'H': return (void *)s_H;  case 'N': return (void *)g_N;
    case 'A': return (void *)g_A;
    case 'a': return (void *)m_add; case 'w': return (void *)m_at; case 'x': return (void *)m_clear;
    case 'y': return (void *)m_addi; case 'z': return (void *)m_ati; case 'S': return (void *)m_seti;
    case 'e': return (void *)m_as; case 'E': return (void *)m_sas;
    }
    return 0;
}
static void add_data(cx_class_t *k, int coding) {
    cx_add_method(k, "copyWithZone:", (void *)d_copy);
    cx_add_method(k, "isEqual:", (void *)d_equal);
    cx_add_method(k, "hash", (void *)d_hash);
    if (coding) {
        cx_add_method(k, "encodeWithCoder:", (void *)d_encode);
        cx_add_method(k, "initWithCoder:", (void *)d_decode);
        cx_add_cmethod(k, "supportsSecureCoding", (void *)d_secure);
    }
}
static void add_protocols(cx_class_t *k, int coding, int copying) {
    static const char *const names[] = {"NSCoding", "NSSecureCoding", "NSCopying"};
    for (int i = 0; i < 3; i++) {
        if (i < 2 && !coding) continue;
        if (i == 2 && !copying) continue;
        void *p = objc_getProtocol(names[i]);
        if (p) class_addProtocol(k, p);
    }
}
/* PBCodable (ProtocolBuffer.framework, privado): a base das mensagens; só o que não depende do formato de fio */
static cx_class_t pbc_c, pbc_m;
static void pbc_init(void) {
    g_pbc = cx_class_named("PBCodable");
    if (!g_pbc) g_pbc = cx_define_class(&pbc_c, &pbc_m, "PBCodable", cx_class_named("NSObject"), 8);
    if (!g_pbc) return;
    add_data(g_pbc, 1);
    add_protocols(g_pbc, 1, 1);
    cx_add_method(g_pbc, "dictionaryRepresentation", (void *)pb_dict);
}

void cx_intents_onda5_init(void) {
    static int done;
    if (done++) return;
    extern void cx_intents_classes_init(void);
    cx_intents_classes_init();                                   /* INIntent, INIntentResponse, resultados... antes */
    pbc_init();
    cx_class_t *ob = cx_class_named("NSObject");
    for (size_t i = 0; i < sizeof P5_TAB / sizeof P5_TAB[0]; i++) {
        const p5_class_t *e = &P5_TAB[i];
        cx_class_t *k = cx_class_named(e->name);
        if (!k) {
            cx_class_t *sup = cx_class_named(e->super);
            if (!sup && !strcmp(e->super, "NSObject")) sup = ob;
            if (!sup) continue;                                  /* superclasse ausente: a classe fica de fora */
            k = cx_define_class(e->c, e->m, e->name, sup, 8);
            if (!k) continue;
        }
        for (const p5_meth_t *m = e->meths; m->sel; m++) {
            void *imp = (m->kind == 'T' || m->kind == 'U') ? m->imp : imp_of(m->kind, m->flag);
            if (!imp) continue;
            if (m->sel[0] == '+') cx_add_cmethod(k, m->sel + 1, imp);
            else cx_add_method(k, m->sel, imp);
        }
        if (!e->pb && (e->secure || e->copy)) add_data(k, e->secure);
        if (!e->pb) add_protocols(k, e->secure, e->copy);
    }
}
