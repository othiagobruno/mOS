/* Brisa: Proxy e os objetos exóticos de proxy (ECMA-262 10.5 e 28.2).
 *
 * Um proxy é um jsobj CL_PROXY sem propriedades próprias, com {alvo, manipulador} em u.px. Cada método interno
 * ([[Get]], [[Set]], [[HasProperty]], [[Delete]], [[OwnPropertyKeys]], [[GetOwnProperty]], [[DefineOwnProperty]],
 * [[GetPrototypeOf]], [[SetPrototypeOf]], [[IsExtensible]], [[PreventExtensions]], [[Call]], [[Construct]])
 * procura a armadilha no manipulador e, sem ela, repassa ao alvo. Os invariantes da especificação que dependem de
 * propriedades não configuráveis do alvo são conferidos; revogar (Proxy.revocable) zera alvo e manipulador.
 *
 * O campo proto do proxy espelha o protótipo do alvo na criação: serve aos caminhos do motor que andam na cadeia
 * direto (instanceof, for-in); Object.getPrototypeOf e Reflect.getPrototypeOf passam pela armadilha. */
#include "js_int.h"

#define NATIVE(name) static jsv name(jsv thisv, int argc, jsv *argv, jsobj *self, int flags)
#define UNUSED_ARGS (void)thisv; (void)argc; (void)argv; (void)self; (void)flags

static int get_trap(jsobj *p, const char *name, jsv *trap) {
    if (p->u.px.handler == JS_NULL) { js_throw_err(E_TYPE, "Não é possível executar '%s' em um proxy revogado", name); return -1; }
    jsv t = js_getn(p->u.px.handler, name);
    if (t == JS_EXC) return -1;
    if (t == JS_UNDEF || t == JS_NULL) { *trap = JS_UNDEF; return 0; }
    if (!js_iscallable(t)) { js_throw_err(E_TYPE, "A armadilha '%s' do proxy não é uma função", name); return -1; }
    *trap = t;
    return 0;
}

/* propriedade própria do alvo comum (não proxy), para os invariantes: flags, ou -1 se não há */
static int target_flags(jsv target, jsstr *k, jsprop **out) {
    if (!jv_isobj(target)) return -1;
    jsobj *t = jv_o(target);
    if (t->cls == CL_PROXY) return -1;
    jsprop *p = js_ownprop(t, k);
    if (!p) return -1;
    if (out) *out = p;
    int f = (int)p->flags;
    if (t->frozen) f |= PF_NOCONF | (p->flags & PF_ACCESSOR ? 0 : PF_RO);
    return f;
}

static bool target_ext(jsv target) {
    if (!jv_isobj(target)) return false;
    jsobj *t = jv_o(target);
    if (t->cls == CL_PROXY) { int r = js_proxy_isext(t); return r > 0; }
    return !t->noext;
}

/* ---------------------------------------------------------------- [[Get]] */
jsv js_proxy_get(jsobj *p, jsstr *k, jsv recv) {
    jsv trap;
    if (get_trap(p, "get", &trap) < 0) return JS_EXC;
    jsv target = p->u.px.target;
    if (trap == JS_UNDEF) return js_get_with_this(target, k, recv);
    jsv a[3] = {target, jv_str(k), recv};
    jsv v = js_call(trap, p->u.px.handler, 3, a);
    if (v == JS_EXC) return JS_EXC;
    jsprop *tp;
    int f = target_flags(target, k, &tp);
    if (f >= 0 && (f & PF_NOCONF)) {
        if (!(f & PF_ACCESSOR) && (f & PF_RO) && !js_samevalue(v, tp->v, false))
            return js_throw_err(E_TYPE, "proxy: 'get' deve devolver o mesmo valor da propriedade fixa '%s' do alvo", k->d);
        if ((f & PF_ACCESSOR) && (tp->v == JS_UNDEF || tp->v == JS_HOLE) && v != JS_UNDEF)
            return js_throw_err(E_TYPE, "proxy: 'get' deve devolver undefined para o acessor sem getter '%s'", k->d);
    }
    return v;
}

/* ---------------------------------------------------------------- [[Set]]: -1 exceção, 0 false, 1 true */
int js_proxy_set(jsobj *p, jsstr *k, jsv v, jsv recv) {
    jsv trap;
    if (get_trap(p, "set", &trap) < 0) return -1;
    jsv target = p->u.px.target;
    if (trap == JS_UNDEF) return js_set_recv(target, k, v, recv);
    jsv a[4] = {target, jv_str(k), v, recv};
    jsv r = js_call(trap, p->u.px.handler, 4, a);
    if (r == JS_EXC) return -1;
    if (!js_truthy(r)) return 0;
    jsprop *tp;
    int f = target_flags(target, k, &tp);
    if (f >= 0 && (f & PF_NOCONF)) {
        if (!(f & PF_ACCESSOR) && (f & PF_RO) && !js_samevalue(v, tp->v, false)) {
            js_throw_err(E_TYPE, "proxy: 'set' não pode mudar a propriedade fixa '%s' do alvo", k->d);
            return -1;
        }
        if ((f & PF_ACCESSOR) && (tp->set == JS_UNDEF || tp->set == JS_HOLE)) {
            js_throw_err(E_TYPE, "proxy: 'set' não pode valer para o acessor sem setter '%s'", k->d);
            return -1;
        }
    }
    return 1;
}

/* ---------------------------------------------------------------- [[HasProperty]] */
int js_proxy_has(jsobj *p, jsstr *k) {
    jsv trap;
    if (get_trap(p, "has", &trap) < 0) return -1;
    jsv target = p->u.px.target;
    if (trap == JS_UNDEF) return js_has(target, jv_str(k));
    jsv a[2] = {target, jv_str(k)};
    jsv r = js_call(trap, p->u.px.handler, 2, a);
    if (r == JS_EXC) return -1;
    if (js_truthy(r)) return 1;
    int f = target_flags(target, k, NULL);
    if (f >= 0) {
        if (f & PF_NOCONF) { js_throw_err(E_TYPE, "proxy: 'has' não pode esconder a propriedade fixa '%s'", k->d); return -1; }
        if (!target_ext(target)) { js_throw_err(E_TYPE, "proxy: 'has' não pode esconder '%s' de um alvo inextensível", k->d); return -1; }
    }
    return 0;
}

/* ---------------------------------------------------------------- [[Delete]] */
int js_proxy_delete(jsobj *p, jsstr *k) {
    jsv trap;
    if (get_trap(p, "deleteProperty", &trap) < 0) return -1;
    jsv target = p->u.px.target;
    if (trap == JS_UNDEF) return js_delete(target, jv_str(k));
    jsv a[2] = {target, jv_str(k)};
    jsv r = js_call(trap, p->u.px.handler, 2, a);
    if (r == JS_EXC) return -1;
    if (!js_truthy(r)) return 0;
    int f = target_flags(target, k, NULL);
    if (f >= 0) {
        if (f & PF_NOCONF) { js_throw_err(E_TYPE, "proxy: 'deleteProperty' não pode apagar a propriedade fixa '%s'", k->d); return -1; }
        if (!target_ext(target)) { js_throw_err(E_TYPE, "proxy: 'deleteProperty' em alvo inextensível"); return -1; }
    }
    return 1;
}

/* ---------------------------------------------------------------- [[OwnPropertyKeys]]: vetor de chaves (strings e símbolos) */
jsobj *js_proxy_ownkeys(jsobj *p) {
    jsv trap;
    if (get_trap(p, "ownKeys", &trap) < 0) return NULL;
    jsv target = p->u.px.target;
    if (trap == JS_UNDEF) return js_ownkeys_all(target);
    jsv a[1] = {target};
    jsv r = js_call(trap, p->u.px.handler, 1, a);
    if (r == JS_EXC) return NULL;
    if (!jv_isobj(r)) { js_throw_err(E_TYPE, "proxy: 'ownKeys' deve devolver um objeto"); return NULL; }
    u32 n = js_lengthof(r);
    if (js_pending()) return NULL;
    jsobj *out = js_newarr(0);
    for (u32 i = 0; i < n; i++) {
        jsv e = js_getidx(r, i);
        if (e == JS_EXC) return NULL;
        if (!jv_isstr(e)) { js_throw_err(E_TYPE, "proxy: 'ownKeys' só pode devolver strings e símbolos"); return NULL; }
        for (u32 j = 0; j < out->alen; j++)
            if (jv_s(out->arr[j]) == jv_s(e) || (!jv_s(e)->sym && !jv_s(out->arr[j])->sym && js_str_eq(jv_s(out->arr[j]), jv_s(e)))) {
                js_throw_err(E_TYPE, "proxy: 'ownKeys' devolveu a chave '%s' repetida", jv_s(e)->d);
                return NULL;
            }
        js_arr_push(out, e);
    }
    /* invariantes: as chaves fixas do alvo comum estão na lista; alvo inextensível exige a lista exata */
    if (jv_isobj(target) && jv_o(target)->cls != CL_PROXY) {
        jsobj *t = jv_o(target);
        bool ext = !t->noext;
        for (u32 i = 0; i < t->nprops; i++) {
            jsprop *tp = &t->props[i];
            if (ext && !(tp->flags & PF_NOCONF) && !t->frozen) continue;
            bool found = false;
            for (u32 j = 0; j < out->alen && !found; j++) found = jv_s(out->arr[j]) == tp->k || (!tp->k->sym && js_str_eq(jv_s(out->arr[j]), tp->k));
            if (!found) { js_throw_err(E_TYPE, "proxy: 'ownKeys' precisa incluir a chave '%s' do alvo", tp->k->d); return NULL; }
        }
        if (!ext && out->alen != t->nprops + ((t->cls == CL_ARRAY || t->cls == CL_ARGUMENTS) ? t->alen : 0)) {
            js_throw_err(E_TYPE, "proxy: 'ownKeys' de alvo inextensível não pode inventar chaves");
            return NULL;
        }
    }
    return out;
}

/* ---------------------------------------------------------------- [[GetOwnProperty]]: descritor completo, undefined ou JS_EXC */
static jsv complete_desc(jsv d) {
    jsobj *o = js_newobj(J.realm->p_object);
    static const int keys[] = {A_value, A_writable, A_get, A_set, A_enumerable, A_configurable};
    bool acc = false, has_any_data = false;
    for (int i = 0; i < 6; i++) {
        int h = js_has(d, jv_str(A[keys[i]]));
        if (h < 0) return JS_EXC;
        if (!h) continue;
        jsv v = js_getk(d, A[keys[i]]);
        if (v == JS_EXC) return JS_EXC;
        if (keys[i] == A_get || keys[i] == A_set) {
            if (v != JS_UNDEF && !js_iscallable(v)) return js_throw_err(E_TYPE, "Getter/setter deve ser uma função");
            acc = true;
        }
        if (keys[i] == A_value || keys[i] == A_writable) has_any_data = true;
        if (keys[i] == A_writable || keys[i] == A_enumerable || keys[i] == A_configurable) v = jv_bool(js_truthy(v));
        js_defprop(o, A[keys[i]], v, 0);
    }
    if (acc && has_any_data) return js_throw_err(E_TYPE, "Descritor com acessor e valor ao mesmo tempo");
    if (acc) {
        if (!js_ownprop(o, A[A_get])) js_defprop(o, A[A_get], JS_UNDEF, 0);
        if (!js_ownprop(o, A[A_set])) js_defprop(o, A[A_set], JS_UNDEF, 0);
    } else {
        if (!js_ownprop(o, A[A_value])) js_defprop(o, A[A_value], JS_UNDEF, 0);
        if (!js_ownprop(o, A[A_writable])) js_defprop(o, A[A_writable], JS_FALSE, 0);
    }
    if (!js_ownprop(o, A[A_enumerable])) js_defprop(o, A[A_enumerable], JS_FALSE, 0);
    if (!js_ownprop(o, A[A_configurable])) js_defprop(o, A[A_configurable], JS_FALSE, 0);
    return jv_obj(o);
}

jsv js_proxy_getdesc(jsobj *p, jsstr *k) {
    jsv trap;
    if (get_trap(p, "getOwnPropertyDescriptor", &trap) < 0) return JS_EXC;
    jsv target = p->u.px.target;
    if (trap == JS_UNDEF) return js_getowndesc(target, k);
    jsv a[2] = {target, jv_str(k)};
    jsv r = js_call(trap, p->u.px.handler, 2, a);
    if (r == JS_EXC) return JS_EXC;
    int f = target_flags(target, k, NULL);
    if (r == JS_UNDEF) {
        if (f >= 0 && (f & PF_NOCONF)) return js_throw_err(E_TYPE, "proxy: 'getOwnPropertyDescriptor' não pode esconder a propriedade fixa '%s'", k->d);
        if (f >= 0 && !target_ext(target)) return js_throw_err(E_TYPE, "proxy: 'getOwnPropertyDescriptor' esconde '%s' de alvo inextensível", k->d);
        return JS_UNDEF;
    }
    if (!jv_isobj(r)) return js_throw_err(E_TYPE, "proxy: 'getOwnPropertyDescriptor' deve devolver um objeto ou undefined");
    jsv d = complete_desc(r);
    if (d == JS_EXC) return JS_EXC;
    jsv conf = js_getk(d, A[A_configurable]);
    if (f < 0 && !target_ext(target)) return js_throw_err(E_TYPE, "proxy: 'getOwnPropertyDescriptor' inventou '%s' em alvo inextensível", k->d);
    if (conf == JS_FALSE && (f < 0 || !(f & PF_NOCONF)))
        return js_throw_err(E_TYPE, "proxy: 'getOwnPropertyDescriptor' marcou '%s' como fixa, mas no alvo ela não é", k->d);
    return d;
}

/* ---------------------------------------------------------------- [[DefineOwnProperty]]: -1, 0 false, 1 true */
int js_proxy_defprop(jsobj *p, jsstr *k, jsv desc) {
    jsv trap;
    if (get_trap(p, "defineProperty", &trap) < 0) return -1;
    jsv target = p->u.px.target;
    if (trap == JS_UNDEF) return js_defown(target, k, desc);
    jsv a[3] = {target, jv_str(k), desc};
    jsv r = js_call(trap, p->u.px.handler, 3, a);
    if (r == JS_EXC) return -1;
    if (!js_truthy(r)) return 0;
    int f = target_flags(target, k, NULL);
    if (f < 0 && !target_ext(target)) { js_throw_err(E_TYPE, "proxy: 'defineProperty' acrescentou '%s' a um alvo inextensível", k->d); return -1; }
    if (jv_isobj(desc)) {
        jsv c = js_getk(desc, A[A_configurable]);
        if (c == JS_EXC) return -1;
        int hc = js_has(desc, jv_str(A[A_configurable]));
        if (hc < 0) return -1;
        if (hc && !js_truthy(c) && (f < 0 || !(f & PF_NOCONF))) {
            js_throw_err(E_TYPE, "proxy: 'defineProperty' marcou '%s' como fixa, mas no alvo ela não é", k->d);
            return -1;
        }
    }
    return 1;
}

/* ---------------------------------------------------------------- protótipo e extensibilidade */
jsv js_proxy_getproto(jsobj *p) {
    jsv trap;
    if (get_trap(p, "getPrototypeOf", &trap) < 0) return JS_EXC;
    jsv target = p->u.px.target;
    if (trap == JS_UNDEF) return js_getproto_full(target);
    jsv a[1] = {target};
    jsv r = js_call(trap, p->u.px.handler, 1, a);
    if (r == JS_EXC) return JS_EXC;
    if (!jv_isobj(r) && r != JS_NULL) return js_throw_err(E_TYPE, "proxy: 'getPrototypeOf' deve devolver um objeto ou null");
    if (!target_ext(target)) {
        jsv tp = js_getproto_full(target);
        if (tp == JS_EXC) return JS_EXC;
        if (tp != r) return js_throw_err(E_TYPE, "proxy: 'getPrototypeOf' de alvo inextensível deve devolver o protótipo do alvo");
    }
    return r;
}

int js_proxy_setproto(jsobj *p, jsv proto) {
    jsv trap;
    if (get_trap(p, "setPrototypeOf", &trap) < 0) return -1;
    jsv target = p->u.px.target;
    if (trap == JS_UNDEF) return js_setproto_full(target, proto);
    jsv a[2] = {target, proto};
    jsv r = js_call(trap, p->u.px.handler, 2, a);
    if (r == JS_EXC) return -1;
    if (!js_truthy(r)) return 0;
    if (!target_ext(target)) {
        jsv tp = js_getproto_full(target);
        if (tp == JS_EXC) return -1;
        if (tp != proto) { js_throw_err(E_TYPE, "proxy: 'setPrototypeOf' não pode trocar o protótipo de alvo inextensível"); return -1; }
    }
    if (jv_isobj(proto)) p->proto = jv_o(proto);
    else if (proto == JS_NULL) p->proto = NULL;
    return 1;
}

int js_proxy_isext(jsobj *p) {
    jsv trap;
    if (get_trap(p, "isExtensible", &trap) < 0) return -1;
    jsv target = p->u.px.target;
    bool te = target_ext(target);
    if (js_pending()) return -1;
    if (trap == JS_UNDEF) return te;
    jsv a[1] = {target};
    jsv r = js_call(trap, p->u.px.handler, 1, a);
    if (r == JS_EXC) return -1;
    if (js_truthy(r) != te) { js_throw_err(E_TYPE, "proxy: 'isExtensible' deve concordar com o alvo"); return -1; }
    return te;
}

int js_proxy_prevext(jsobj *p) {
    jsv trap;
    if (get_trap(p, "preventExtensions", &trap) < 0) return -1;
    jsv target = p->u.px.target;
    if (trap == JS_UNDEF) return js_prevext_full(target);
    jsv a[1] = {target};
    jsv r = js_call(trap, p->u.px.handler, 1, a);
    if (r == JS_EXC) return -1;
    if (!js_truthy(r)) return 0;
    if (target_ext(target)) { js_throw_err(E_TYPE, "proxy: 'preventExtensions' devolveu true, mas o alvo segue extensível"); return -1; }
    return 1;
}

/* ---------------------------------------------------------------- [[Call]] e [[Construct]] */
jsv js_proxy_call(jsobj *p, jsv thisv, int argc, jsv *argv) {
    jsv trap;
    if (get_trap(p, "apply", &trap) < 0) return JS_EXC;
    jsv target = p->u.px.target;
    if (trap == JS_UNDEF) return js_call(target, thisv, argc, argv);
    jsv a[3] = {target, thisv, jv_obj(js_arr_from(argv, argc))};
    return js_call(trap, p->u.px.handler, 3, a);
}

jsv js_proxy_construct(jsobj *p, int argc, jsv *argv, jsv newtarget) {
    jsv trap;
    if (get_trap(p, "construct", &trap) < 0) return JS_EXC;
    jsv target = p->u.px.target;
    if (trap == JS_UNDEF) return js_construct(target, argc, argv, newtarget);
    jsv a[3] = {target, jv_obj(js_arr_from(argv, argc)), newtarget};
    jsv r = js_call(trap, p->u.px.handler, 3, a);
    if (r == JS_EXC) return JS_EXC;
    if (!jv_isobj(r)) return js_throw_err(E_TYPE, "proxy: 'construct' deve devolver um objeto");
    return r;
}

/* ---------------------------------------------------------------- construtor e Proxy.revocable */
static jsv proxy_create(jsv target, jsv handler) {
    if (!jv_isobj(target)) return js_throw_err(E_TYPE, "Proxy: o alvo deve ser um objeto");
    if (!jv_isobj(handler)) return js_throw_err(E_TYPE, "Proxy: o manipulador deve ser um objeto");
    jsobj *t = jv_o(target);
    jsobj *p = js_newobj_cls(CL_PROXY, t->proto);
    p->u.px.target = target;
    p->u.px.handler = handler;
    p->u.px.call = js_iscallable(target);
    p->u.px.ctor = js_isctor(target);
    return jv_obj(p);
}

NATIVE(proxy_ctor) {
    UNUSED_ARGS;
    if (!(flags & NF_NEW)) return js_throw_err(E_TYPE, "O construtor Proxy precisa de 'new'");
    return proxy_create(ARG(0), ARG(1));
}

NATIVE(proxy_revoke) {
    UNUSED_ARGS;
    jsv pv = self->u.nat.data;
    if (jv_isobj(pv) && jv_o(pv)->cls == CL_PROXY) {
        jv_o(pv)->u.px.target = JS_NULL;
        jv_o(pv)->u.px.handler = JS_NULL;
    }
    self->u.nat.data = JS_NULL;
    return JS_UNDEF;
}

NATIVE(proxy_revocable) {
    UNUSED_ARGS;
    jsv p = proxy_create(ARG(0), ARG(1));
    if (p == JS_EXC) return JS_EXC;
    jsobj *rv = js_newnative(proxy_revoke, "", 0, 0);
    rv->u.nat.data = p;
    jsobj *o = js_newobj(J.realm->p_object);
    js_defn(o, "proxy", p, 0);
    js_defn(o, "revoke", jv_obj(rv), 0);
    return jv_obj(o);
}

void js_proxy_init(jsrealm *r, jsobj *g) {
    jsobj *c = js_newctor(proxy_ctor, "Proxy", 2, NULL);   /* sem a propriedade prototype (28.2.2) */
    js_defnative(c, "revocable", proxy_revocable, 2, 0);
    js_defn(g, "Proxy", jv_obj(c), PF_NOENUM);
}
