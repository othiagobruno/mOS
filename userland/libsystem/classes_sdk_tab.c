/*
 * mOS libSystem — classes públicas do SDK que nenhum pedaço do mOS implementava, da cauda dos frameworks pequenos
 * (SceneKit, MapKit, CloudKit, CoreMotion, ModelIO, GameplayKit, MLCompute, MPSGraph, FSKit, PencilKit, MetricKit,
 * CryptoTokenKit, Accessibility, CoreMIDI, Photos...). Sem a classe, o OBJC_CLASS_$_ do app não tinha onde ligar.
 *
 * Quase todas são recipientes de propriedades (descritores, resultados, eventos, dados de sensor, configurações). As
 * tabelas em classes_sdk_tab.inc saem das assinaturas dos headers do MacOSX.sdk (só o nome da classe, a superclasse,
 * as propriedades com tipo e atributos, e os inits e fábricas com os tipos e os nomes dos parâmetros). O gerador não
 * faz parte do build: um parser dos @interface dos headers de cada framework que escreve, por classe,
 *   P_X[] = "rcT:nome[:getter]"   r/w = readonly/readwrite, c = copy, T = tipo (abaixo)
 *   M_X[] = "Ksel|tipos|chaves"    K = '-' init, '+' fábrica, '*' singleton (+shared..., +default...)
 * Tipos: o objeto, k bloco, B BOOL, q/Q inteiro de 64 bits com/sem sinal, i/I de 32, S de 16 e C de 8 bits sem sinal,
 * f float, d double/CGFloat, P par de doubles (CGPoint, CGSize, CLLocationCoordinate2D...), 3 três doubles
 * (SCNVector3, CMAcceleration...), 4 quatro doubles (CGRect, SCNVector4, NSEdgeInsets...), R NSRange.
 *
 * O comportamento é o do objeto recém-criado do macOS:
 *  - o getter devolve o que foi gravado, com o tipo do header; o que não foi gravado é nil/0/NO/zero;
 *  - o init e a fábrica gravam cada argumento na chave com o nome do parâmetro (os headers usam o nome da propriedade:
 *    initWithName:value: -> name, value). Um único IMP serve todas as assinaturas: os argumentos inteiros e ponteiros
 *    vêm nos registradores de inteiro (rdx..r9 no x86_64, x2..x5 no arm64) e os de ponto flutuante em xmm0..7 / d0..7,
 *    na ordem, independentes uns dos outros, então o IMP lê os dois bancos e consome pelo tipo de cada argumento. Por
 *    isso o gerador só aceita inits de até 4 palavras inteiras e 8 de ponto flutuante, sem struct de 3 ou mais doubles;
 *  - as classes NSCopying/NSSecureCoding copiam, comparam (isEqual:/hash pelo valor) e se codificam com o que guardam;
 *  - +shared.../+default... devolvem sempre o mesmo objeto.
 * Uma propriedade que a superclasse do mOS já implementa (NSView, NSObject...) não é coberta: vale a de verdade.
 * Os métodos de serviço (renderizar uma cena, consultar um servidor, ler um sensor) não estão aqui: o runtime do mOS
 * responde nil/0 a um seletor que a classe não tem, como um serviço ausente.
 *
 * Registro: cx_sdk_tab_classes_init(), chamado no fim do cx_corpus_classes_init (classes_corpus.c), depois de todas as
 * outras classes: a superclasse é procurada pelo nome nessa hora (SCNGeometry, SKNode, NSView, MKOverlayRenderer...).
 */
#include "foundation.h"
#include "libc.h"

id objc_autorelease(id o);
id objc_retain(id o);
void objc_release(id o);
const char *sel_getName(SEL s);
void _Block_release(const void *b);
void objc_setAssociatedObject(id o, const void *k, id v, u64 policy);
id objc_getAssociatedObject(id o, const void *k);

typedef struct { cx_class_t *c, *m; const char *name, *super; const char *const *props, *const *meths; int data; } ft_class_t;
#include "classes_sdk_tab.inc"

#define NTAB (sizeof FT_TAB / sizeof FT_TAB[0])
static id cls(const char *n) { return (id)cx_class_named(n); }

/* ---------------------------------------------------------------- armazenamento: um dicionário associado ao objeto */
static char k_bag;
static id bag(id s, int make) {
    id b = objc_getAssociatedObject(s, &k_bag);
    if (!b && make) { b = MSG0(id, cls("NSMutableDictionary"), "dictionary"); objc_setAssociatedObject(s, &k_bag, b, 1 /* RETAIN_NONATOMIC */); }
    return b;
}
static id st_get(id s, const char *k) { id b = bag(s, 0); return b ? MSG(id, b, "objectForKey:", cx_str(k)) : 0; }
static void st_put(id s, const char *k, id v) {
    if (v) MSG(void, bag(s, 1), "setObject:forKey:", v, cx_str(k));
    else { id b = bag(s, 0); if (b) MSG(void, b, "removeObjectForKey:", cx_str(k)); }
}

/* seletor -> chave: os setters (setXAxis: -> xAxis) e os getters com getter= (isEnabled -> enabled) */
#define HT 8192
static struct { SEL s; const char *k; } g_keys[HT];
static void key_put(SEL s, const char *k) {
    u32 i = (u32)((u64)s >> 3) & (HT - 1);
    for (u32 n = 0; n < HT; n++, i = (i + 1) & (HT - 1)) {
        if (g_keys[i].s == s) return;                            /* o primeiro registro vale */
        if (!g_keys[i].s) { g_keys[i].s = s; g_keys[i].k = k; return; }
    }
}
static const char *key_of(SEL s) {
    u32 i = (u32)((u64)s >> 3) & (HT - 1);
    for (u32 n = 0; n < HT && g_keys[i].s; n++, i = (i + 1) & (HT - 1)) if (g_keys[i].s == s) return g_keys[i].k;
    return sel_getName(s);
}

/* (classe, seletor) -> "tipos|chaves" dos inits e fábricas */
#define MT 4096
static struct { cx_class_t *k; SEL s; const char *d; } g_meth[MT];
static void meth_put(cx_class_t *k, SEL s, const char *d) {
    u32 i = (u32)(((u64)s >> 3) ^ ((u64)k >> 4)) & (MT - 1);
    for (u32 n = 0; n < MT; n++, i = (i + 1) & (MT - 1))
        if (!g_meth[i].s) { g_meth[i].k = k; g_meth[i].s = s; g_meth[i].d = d; return; }
}
static const char *meth_get1(cx_class_t *k, SEL s) {
    u32 i = (u32)(((u64)s >> 3) ^ ((u64)k >> 4)) & (MT - 1);
    for (u32 n = 0; n < MT && g_meth[i].s; n++, i = (i + 1) & (MT - 1)) if (g_meth[i].s == s && g_meth[i].k == k) return g_meth[i].d;
    return 0;
}
static const char *meth_get(cx_class_t *k, SEL s) {                /* a classe ou a superclasse que declarou o seletor */
    for (; k; k = k->super) { const char *d = meth_get1(k, s); if (d) return d; }
    return 0;
}

/* ---------------------------------------------------------------- valores */
typedef struct { double a, b; } v2_t;
typedef struct { double a, b, c; } v3_t;
typedef struct { double a, b, c, d; } v4_t;
typedef struct { u64 loc, len; } rg_t;
static id num_u(u64 v) { return MSG(id, cls("NSNumber"), "numberWithUnsignedLongLong:", v); }
static id num_b(BOOL v) { return MSG(id, cls("NSNumber"), "numberWithBool:", v); }
static id blob(const void *p, u64 n) { return MSG(id, cls("NSData"), "dataWithBytes:length:", p, n); }
static void unblob(id v, void *out, u64 n) {
    memset(out, 0, n);
    if (v && MSG0(u64, v, "length") >= n) memcpy(out, MSG0(const void *, v, "bytes"), n);
}
static int copyable(id v) {                                       /* o que um init copia, como as propriedades copy */
    static const char *const kinds[] = {"NSString", "NSArray", "NSDictionary", "NSSet", "NSData", "NSAttributedString", "NSOrderedSet", 0};
    cx_class_t *k = object_getClass(v);
    for (int i = 0; kinds[i]; i++) { cx_class_t *b = cx_class_named(kinds[i]); if (b && cx_is_subclass(k, b)) return 1; }
    return 0;
}

/* getters */
static id g_o(id s, SEL c) { return st_get(s, key_of(c)); }
static BOOL g_B(id s, SEL c) { id v = st_get(s, key_of(c)); return v ? MSG0(BOOL, v, "boolValue") : NO; }
static i64 g_q(id s, SEL c) { id v = st_get(s, key_of(c)); return v ? MSG0(i64, v, "longLongValue") : 0; }
static u64 g_Q(id s, SEL c) { id v = st_get(s, key_of(c)); return v ? MSG0(u64, v, "unsignedLongLongValue") : 0; }
static int g_i(id s, SEL c) { return (int)g_q(s, c); }
static unsigned g_I(id s, SEL c) { return (unsigned)g_Q(s, c); }
static unsigned short g_S(id s, SEL c) { return (unsigned short)g_Q(s, c); }
static unsigned char g_C(id s, SEL c) { return (unsigned char)g_Q(s, c); }
static double g_d(id s, SEL c) { id v = st_get(s, key_of(c)); return v ? MSG0(double, v, "doubleValue") : 0; }
static float g_f(id s, SEL c) { return (float)g_d(s, c); }
static v2_t g_P(id s, SEL c) { v2_t r; unblob(st_get(s, key_of(c)), &r, sizeof r); return r; }
static v3_t g_3(id s, SEL c) { v3_t r; unblob(st_get(s, key_of(c)), &r, sizeof r); return r; }
static v4_t g_4(id s, SEL c) { v4_t r; unblob(st_get(s, key_of(c)), &r, sizeof r); return r; }
static rg_t g_R(id s, SEL c) { rg_t r; unblob(st_get(s, key_of(c)), &r, sizeof r); return r; }

/* setters */
static void s_o(id s, SEL c, id v) { st_put(s, key_of(c), v); }
static void s_c(id s, SEL c, id v) { id cp = v ? MSG0(id, v, "copy") : 0; st_put(s, key_of(c), cp); if (cp) objc_release(cp); }
static void s_k(id s, SEL c, void *b) { id cp = b ? (id)_Block_copy(b) : 0; st_put(s, key_of(c), cp); if (cp) _Block_release(cp); }
static void s_B(id s, SEL c, BOOL v) { st_put(s, key_of(c), num_b(v)); }
static void s_q(id s, SEL c, i64 v) { st_put(s, key_of(c), cx_num_i(v)); }
static void s_Q(id s, SEL c, u64 v) { st_put(s, key_of(c), num_u(v)); }
static void s_i(id s, SEL c, int v) { st_put(s, key_of(c), cx_num_i(v)); }
static void s_I(id s, SEL c, unsigned v) { st_put(s, key_of(c), num_u(v)); }
static void s_S(id s, SEL c, unsigned short v) { st_put(s, key_of(c), num_u(v)); }
static void s_C(id s, SEL c, unsigned char v) { st_put(s, key_of(c), num_u(v)); }
static void s_d(id s, SEL c, double v) { st_put(s, key_of(c), cx_num_d(v)); }
static void s_f(id s, SEL c, float v) { st_put(s, key_of(c), cx_num_d((double)v)); }
static void s_P(id s, SEL c, v2_t v) { st_put(s, key_of(c), blob(&v, sizeof v)); }
static void s_3(id s, SEL c, v3_t v) { st_put(s, key_of(c), blob(&v, sizeof v)); }
static void s_4(id s, SEL c, v4_t v) { st_put(s, key_of(c), blob(&v, sizeof v)); }
static void s_R(id s, SEL c, rg_t v) { st_put(s, key_of(c), blob(&v, sizeof v)); }

static void *getter_for(char t) {
    switch (t) {
    case 'B': return (void *)g_B; case 'q': return (void *)g_q; case 'Q': return (void *)g_Q; case 'i': return (void *)g_i;
    case 'I': return (void *)g_I; case 'S': return (void *)g_S; case 'C': return (void *)g_C; case 'd': return (void *)g_d;
    case 'f': return (void *)g_f; case 'P': return (void *)g_P; case '3': return (void *)g_3; case '4': return (void *)g_4;
    case 'R': return (void *)g_R;
    }
    return (void *)g_o;                                           /* o, k */
}
static void *setter_for(char t, char cp) {
    switch (t) {
    case 'k': return (void *)s_k; case 'B': return (void *)s_B; case 'q': return (void *)s_q; case 'Q': return (void *)s_Q;
    case 'i': return (void *)s_i; case 'I': return (void *)s_I; case 'S': return (void *)s_S; case 'C': return (void *)s_C;
    case 'd': return (void *)s_d; case 'f': return (void *)s_f; case 'P': return (void *)s_P; case '3': return (void *)s_3;
    case '4': return (void *)s_4; case 'R': return (void *)s_R;
    }
    return cp == 'c' ? (void *)s_c : (void *)s_o;
}

/* ---------------------------------------------------------------- inits e fábricas */
typedef union { double d; float f; u64 u; } fp_t;
/* grava os argumentos (lidos dos dois bancos de registradores) nas chaves "a,b,c" da descrição "tipos|chaves" */
static void store_args(id o, const char *desc, const u64 *iv, const double *fv) {
    const char *t = desc, *k = strchr(desc, '|');
    if (!k) return;
    k++;
    int ni = 0, nf = 0;
    for (; *t && *t != '|'; t++) {
        char key[128];
        size_t m = 0;
        while (*k && *k != ',' && m + 1 < sizeof key) key[m++] = *k++;
        key[m] = 0;
        if (*k == ',') k++;
        id v = 0;
        int own = 0;
        switch (*t) {
        case 'o': {
            id a = (id)iv[ni++];
            if (a && copyable(a)) { v = MSG0(id, a, "copy"); own = 1; } else v = a;
            break;
        }
        case 'k': { void *b = (void *)iv[ni++]; if (b) { v = (id)_Block_copy(b); own = 2; } break; }
        case 'B': v = num_b((BOOL)(iv[ni++] & 0xff)); break;
        case 'q': v = cx_num_i((i64)iv[ni++]); break;
        case 'Q': v = num_u(iv[ni++]); break;
        case 'i': v = cx_num_i((int)iv[ni++]); break;
        case 'I': v = num_u((unsigned)iv[ni++]); break;
        case 'S': v = num_u(iv[ni++] & 0xffff); break;
        case 'C': v = num_u(iv[ni++] & 0xff); break;
        case 'R': { rg_t r = {iv[ni], iv[ni + 1]}; ni += 2; v = blob(&r, sizeof r); break; }
        case 'd': v = cx_num_d(fv[nf++]); break;
        case 'f': { fp_t x; x.d = fv[nf++]; v = cx_num_d((double)x.f); break; }   /* o float vem nos 32 bits de baixo */
        case 'P': { v2_t p = {fv[nf], fv[nf + 1]}; nf += 2; v = blob(&p, sizeof p); break; }
        }
        if (key[0]) st_put(o, key, v);
        if (own == 1) objc_release(v);
        else if (own == 2) _Block_release(v);
    }
}
static id ft_init(id s, SEL c, u64 a0, u64 a1, u64 a2, u64 a3, double f0, double f1, double f2, double f3, double f4,
                  double f5, double f6, double f7) {
    if (!s) return 0;
    const char *d = meth_get(object_getClass(s), c);
    u64 iv[4] = {a0, a1, a2, a3};
    double fv[8] = {f0, f1, f2, f3, f4, f5, f6, f7};
    if (d) store_args(s, d, iv, fv);
    return s;
}
static id ft_new(id k, SEL c, u64 a0, u64 a1, u64 a2, u64 a3, double f0, double f1, double f2, double f3, double f4,
                 double f5, double f6, double f7) {
    id o = MSG0(id, MSG0(id, k, "alloc"), "init");
    if (!o) return 0;
    const char *d = meth_get((cx_class_t *)k, c);
    u64 iv[4] = {a0, a1, a2, a3};
    double fv[8] = {f0, f1, f2, f3, f4, f5, f6, f7};
    if (d) store_args(o, d, iv, fv);
    return objc_autorelease(o);
}
static id ft_shared(id k, SEL c) {
    (void)c;
    static struct { id k, o; } one[64];
    for (int i = 0; i < 64; i++) {
        if (one[i].k == k) return one[i].o;
        if (!one[i].k) { one[i].k = k; one[i].o = MSG0(id, MSG0(id, k, "alloc"), "init"); return one[i].o; }
    }
    return objc_autorelease(MSG0(id, MSG0(id, k, "alloc"), "init"));
}

/* ---------------------------------------------------------------- cópia, igualdade e codificação */
static id d_copy(id s, SEL c, void *zone) {
    (void)c; (void)zone;
    id n = MSG0(id, MSG0(id, (id)object_getClass(s), "alloc"), "init");
    id b = bag(s, 0);
    if (n && b) { id cp = MSG0(id, b, "mutableCopy"); objc_setAssociatedObject(n, &k_bag, cp, 1); objc_release(cp); }
    return n;
}
static BOOL d_equal(id s, SEL c, id o) {
    (void)c;
    if (s == o) return YES;
    if (!o || object_getClass(o) != object_getClass(s)) return NO;
    id a = bag(s, 0), b = bag(o, 0);
    u64 na = a ? MSG0(u64, a, "count") : 0, nb = b ? MSG0(u64, b, "count") : 0;
    if (!na && !nb) return YES;
    return a && b && MSG(BOOL, a, "isEqual:", b);
}
static u64 d_hash(id s, SEL c) {
    (void)c;
    id b = bag(s, 0);
    return (u64)object_getClass(s) * 31u + (b ? MSG0(u64, b, "count") : 0);
}
#define CODER_KEY "mOS.propriedades"
static void d_encode(id s, SEL c, id coder) { (void)c; if (coder) MSG(void, coder, "encodeObject:forKey:", bag(s, 1), cx_str(CODER_KEY)); }
static id d_decode(id s, SEL c, id coder) {
    (void)c;
    if (!s || !coder) return s;
    id d = MSG(id, coder, "decodeObjectForKey:", cx_str(CODER_KEY));
    if (d) { id cp = MSG0(id, d, "mutableCopy"); objc_setAssociatedObject(s, &k_bag, cp, 1); objc_release(cp); }
    return s;
}
static BOOL d_secure(id k, SEL c) { (void)k; (void)c; return YES; }

/* ---------------------------------------------------------------- registro */
static void setter_name(const char *name, char *out, size_t cap) {
    snprintf(out, cap, "set%c%s:", name[0] >= 'a' && name[0] <= 'z' ? name[0] - 32 : name[0], name + 1);
}
static char *dup_str(const char *s, size_t n) {
    char *d = malloc(n + 1);
    if (d) { memcpy(d, s, n); d[n] = 0; }
    return d;
}
/* ext: a primeira superclasse que não é desta tabela (o que ela já implementa fica com ela) */
static void reg_props(cx_class_t *k, cx_class_t *ext, const char *const *props) {
    for (int i = 0; props[i]; i++) {
        const char *e = props[i];
        char ro = e[0], cp = e[1], t = e[2];
        const char *nm = e + 4, *colon = strchr(nm, ':');
        size_t nl = colon ? (size_t)(colon - nm) : strlen(nm);
        char *name = dup_str(nm, nl);
        if (!name) continue;
        const char *getter = colon ? colon + 1 : name;
        SEL gs = sel_registerName(getter);
        if (!(ext && cx_lookup(ext, gs))) {
            if (colon) key_put(gs, name);
            cx_add_method(k, getter, getter_for(t));
        }
        if (ro == 'w') {
            char set[140];
            setter_name(name, set, sizeof set);
            SEL ss = sel_registerName(set);
            if (!(ext && cx_lookup(ext, ss))) {
                key_put(ss, name);
                cx_add_method(k, set, setter_for(t, cp));
            }
        }
    }
}
static void reg_meths(cx_class_t *k, cx_class_t *ext, const char *const *meths) {
    for (int i = 0; meths[i]; i++) {
        const char *e = meths[i], *bar = strchr(e, '|');
        if (!bar) continue;
        char *sel = dup_str(e + 1, (size_t)(bar - e - 1));
        if (!sel) continue;
        SEL ms = sel_registerName(sel);
        if (ext && cx_lookup(e[0] == '-' ? ext : ext->isa, ms)) { free(sel); continue; }   /* o init de verdade da superclasse */
        meth_put(k, ms, bar + 1);
        if (e[0] == '-') cx_add_method(k, sel, (void *)ft_init);
        else if (e[0] == '+') cx_add_cmethod(k, sel, (void *)ft_new);
        else cx_add_cmethod(k, sel, (void *)ft_shared);
    }
}

void cx_sdk_tab_classes_init(void) {
    static int done;
    if (done++) return;
    static cx_class_t *ext[NTAB];
    cx_class_t *ob = cx_class_named("NSObject");
    for (size_t i = 0; i < NTAB; i++) {
        const ft_class_t *e = &FT_TAB[i];
        if (cx_class_named(e->name)) { ext[i] = 0; continue; }    /* outra parte do mOS já tem a classe: vale a dela */
        cx_class_t *sup = cx_class_named(e->super);
        if (!sup) sup = ob;
        cx_define_class(e->c, e->m, e->name, sup, 8);
        ext[i] = sup;                                            /* a superclasse é desta tabela? herda o ext dela */
        for (size_t j = 0; j < i; j++) if (FT_TAB[j].c == sup) { ext[i] = ext[j]; break; }
        reg_props(e->c, ext[i], e->props);
        reg_meths(e->c, ext[i], e->meths);
        if (e->data && ext[i] == ob) {
            cx_add_method(e->c, "copyWithZone:", (void *)d_copy);
            cx_add_method(e->c, "isEqual:", (void *)d_equal);
            cx_add_method(e->c, "hash", (void *)d_hash);
            cx_add_method(e->c, "encodeWithCoder:", (void *)d_encode);
            cx_add_method(e->c, "initWithCoder:", (void *)d_decode);
            cx_add_cmethod(e->c, "supportsSecureCoding", (void *)d_secure);
        }
    }
}
