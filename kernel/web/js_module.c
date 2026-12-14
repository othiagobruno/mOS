/* mOS — motor JavaScript "Brisa": módulos ES (import/export, import() dinâmico, <script type="module">)
 *
 * Cada módulo é um registro (objeto CL_MODULE) guardado no mapa do reino por URL absoluta: é baixado
 * pela mesma fila do fetch (http/https/file), analisado, ligado e avaliado uma única vez.
 * Ligação: cada módulo tem um ambiente próprio (pai = escopo léxico global) e um objeto namespace
 * cujas propriedades são acessores — as importações apontam para [namespace, nome], então os
 * bindings são vivos (mudanças no módulo exportador aparecem em quem importou). */
#include "js_int.h"

#define NATIVE(name) static jsv name(jsv thisv, int argc, jsv *argv, jsobj *self, int flags)
#define UNUSED_ARGS (void)thisv; (void)argc; (void)argv; (void)self; (void)flags

enum { M_FETCHING, M_PARSED, M_LINKED, M_EVALUATING, M_DONE, M_ERROR, M_ASYNC };   /* M_ASYNC: await no topo pendente */

typedef struct jsmodule {
    char url[1024];
    int state;
    jsscript *script;
    jsenv *env;
    jsobj *ns;
    jsv error;
    jsobj *deps;        /* vetor de registros, paralelo a script->mreq */
    u32 visit;
} jsmodule;

static u32 visit_gen;

static jsmodule *M(jsobj *o) { return o->u.mod; }

void js_module_mark(jsobj *o) {
    jsmodule *m = M(o);
    if (!m) return;
    gc_mark_ptr(m->script);
    gc_mark_ptr(m->env);
    gc_mark_ptr(m->ns);
    gc_mark_val(m->error);
    gc_mark_ptr(m->deps);
}

void js_module_free(jsobj *o) { kfree(o->u.mod); o->u.mod = NULL; }

static jsobj *registry(void) {
    jsrealm *r = J.realm;
    if (!r->modules) r->modules = js_newobj(NULL);
    if (!r->modjobs) r->modjobs = js_newarr(0);
    return r->modules;
}

static jsobj *new_module(const char *url) {
    jsobj *o = js_newobj_cls(CL_MODULE, NULL);
    jsmodule *m = kcalloc(1, sizeof(jsmodule));
    if (!m) panic("JS: memória esgotada (módulo)");
    strncpy(m->url, url, sizeof m->url - 1);
    m->state = M_FETCHING;
    m->error = JS_UNDEF;
    o->u.mod = m;
    js_defprop(registry(), js_strz(url), jv_obj(o), 0);
    return o;
}

static jsobj *get_module(const char *url) {
    jsprop *p = js_ownprop(registry(), js_strz(url));
    if (p) return jv_o(p->v);
    jsobj *o = new_module(url);
    js_net_fetch_module(J.realm->page, url, o);
    return o;
}

static void check_jobs(void);

static void fail(jsmodule *m, jsv err) {
    m->state = M_ERROR;
    m->error = err;
}

/* ---------------------------------------------------------------- import maps (HTML 8.1.5.3 e 8.1.5.4)
 * O mapa do reino fica num objeto escondido do global: {imports: {chave: URL}, scopes: {prefixo: {chave: URL}}},
 * com chaves e endereços já normalizados (URL absoluta quando o especificador parece URL). */
#define IMAP_KEY "\001imap"

static bool has_scheme(const char *s) {
    if (!((s[0] >= 'a' && s[0] <= 'z') || (s[0] >= 'A' && s[0] <= 'Z'))) return false;
    const char *q = s + 1;
    while ((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z') || (*q >= '0' && *q <= '9') || *q == '+' || *q == '-' || *q == '.') q++;
    return *q == ':';
}

/* "resolve a URL-like module specifier": /, ./, ../ relativos à base; URL absoluta como está; o resto não é URL */
static bool url_like(const char *base, const char *spec, char *out, int cap) {
    if (spec[0] == '/' || !strncmp(spec, "./", 2) || !strncmp(spec, "../", 3)) { url_resolve(base, spec, out, cap); return true; }
    if (has_scheme(spec)) { snprintf(out, (usize)cap, "%s", spec); return true; }
    return false;
}

static jsobj *imap(bool create) {
    jsobj *g = J.realm->global;
    jsprop *pp = js_ownprop(g, js_intern(IMAP_KEY, -1));
    if (pp && jv_isobj(pp->v)) return jv_o(pp->v);
    if (!create) return NULL;
    jsobj *m = js_newobj(NULL);
    js_defprop(m, js_intern("imports", -1), jv_obj(js_newobj(NULL)), 0);
    js_defprop(m, js_intern("scopes", -1), jv_obj(js_newobj(NULL)), 0);
    js_defprop(g, js_intern(IMAP_KEY, -1), jv_obj(m), PF_NOENUM);
    return m;
}

/* "sort and normalize a module specifier map", juntando ao mapa existente (as chaves que já existem ficam) */
static void imap_merge_map(jsobj *dst, jsv src, const char *base) {
    if (!jv_isobj(src)) return;
    jsobj *o = jv_o(src);
    for (u32 i = 0; i < o->nprops; i++) {
        jsstr *k = o->props[i].k;
        if (!k || k->sym || !k->len || !jv_isstr(o->props[i].v)) continue;
        char nk[1024], addr[1024];
        if (!url_like(base, k->d, nk, sizeof nk)) snprintf(nk, sizeof nk, "%s", k->d);
        const char *v = jv_s(o->props[i].v)->d;
        if (!url_like(base, v, addr, sizeof addr)) continue;   /* endereço inválido: a entrada vira null (ignorada) */
        if (nk[strlen(nk) - 1] == '/' && addr[strlen(addr) - 1] != '/') continue;   /* prefixo sem barra no endereço */
        jsstr *key = js_strz(nk);
        if (js_ownprop(dst, key)) continue;
        js_defprop(dst, key, jv_str(js_strz(addr)), 0);
    }
}

void js_module_add_importmap(const char *text, int len, const char *base) {
    jsstr *src = js_strn(text, len);
    jsv v = js_json_parse(src, JS_UNDEF);
    if (v == JS_EXC || !jv_isobj(v)) {
        if (v == JS_EXC) (void)js_catch();
        js_console_log(3, "importmap: JSON inválido");
        return;
    }
    js_push_root(v);
    jsobj *m = imap(true);
    jsv imp = js_getn(v, "imports"), sc = js_getn(v, "scopes");
    imap_merge_map(jv_o(js_getn(jv_obj(m), "imports")), imp, base);
    if (jv_isobj(sc)) {
        jsobj *so = jv_o(sc), *dst = jv_o(js_getn(jv_obj(m), "scopes"));
        for (u32 i = 0; i < so->nprops; i++) {
            jsstr *k = so->props[i].k;
            if (!k || k->sym) continue;
            char sk[1024];
            url_resolve(base, k->d, sk, sizeof sk);
            jsstr *key = js_strz(sk);
            jsprop *ex = js_ownprop(dst, key);
            jsobj *t;
            if (ex && jv_isobj(ex->v)) t = jv_o(ex->v);
            else { t = js_newobj(NULL); js_defprop(dst, key, jv_obj(t), 0); }
            imap_merge_map(t, so->props[i].v, base);
        }
    }
    js_pop_roots(1);
}

/* "resolve an imports match": a chave igual, ou o maior prefixo terminado em / */
static bool imap_match(jsv map, const char *norm, char *out, int cap) {
    if (!jv_isobj(map)) return false;
    jsobj *o = jv_o(map);
    const char *bk = NULL, *bv = NULL;
    usize bl = 0;
    for (u32 i = 0; i < o->nprops; i++) {
        jsstr *k = o->props[i].k;
        if (!k || !jv_isstr(o->props[i].v)) continue;
        if (!strcmp(k->d, norm)) { snprintf(out, (usize)cap, "%s", jv_s(o->props[i].v)->d); return true; }
        if (k->len && k->d[k->len - 1] == '/' && !strncmp(norm, k->d, k->len) && k->len > bl) {
            bk = k->d; bv = jv_s(o->props[i].v)->d; bl = k->len;
        }
    }
    if (!bk) return false;
    snprintf(out, (usize)cap, "%s%s", bv, norm + bl);
    return true;
}

/* "resolve a module specifier": devolve false (TypeError) para um nome nu que nenhum mapa resolve */
static bool resolve_spec(const char *base, const char *spec, char *out, int cap) {
    char asurl[1024];
    bool isurl = url_like(base, spec, asurl, sizeof asurl);
    const char *norm = isurl ? asurl : spec;
    jsobj *m = imap(false);
    if (m) {
        jsv sc = js_getn(jv_obj(m), "scopes");
        if (jv_isobj(sc)) {
            /* escopos do mais específico (maior prefixo) para o menos */
            jsobj *so = jv_o(sc);
            bool used[256] = {0};
            for (u32 round = 0; round < so->nprops && round < 256; round++) {
                int best = -1;
                u32 bl = 0;
                for (u32 i = 0; i < so->nprops && i < 256; i++) {
                    jsstr *k = so->props[i].k;
                    if (used[i] || !k) continue;
                    bool hit = !strcmp(k->d, base) || (k->len && k->d[k->len - 1] == '/' && !strncmp(base, k->d, k->len));
                    if (hit && (best < 0 || k->len > bl)) { best = (int)i; bl = k->len; }
                }
                if (best < 0) break;
                used[best] = true;
                if (imap_match(so->props[best].v, norm, out, cap)) return true;
            }
        }
        if (imap_match(js_getn(jv_obj(m), "imports"), norm, out, cap)) return true;
    }
    if (isurl) { snprintf(out, (usize)cap, "%s", asurl); return true; }
    return false;
}

/* registro de módulo já com erro (especificador que não resolve) */
static jsobj *bad_module(const char *spec) {
    char key[1100];
    snprintf(key, sizeof key, "\001spec:%s", spec);
    jsprop *p = js_ownprop(registry(), js_strz(key));
    if (p) return jv_o(p->v);
    jsobj *o = new_module(key);
    fail(M(o), jv_obj(js_make_err(E_TYPE, js_str_fmt("Não foi possível resolver o especificador de módulo \"%s\": "
                                                       "nomes nus precisam de um import map", spec))));
    return o;
}

static void set_source(jsobj *o, const char *src, int len) {
    jsmodule *m = M(o);
    jsstr *err = NULL;
    jsscript *s = js_parse_ex(src, len, m->url, 1, true, &err);
    if (!s) {
        jsv e = jv_obj(js_make_err(E_SYNTAX, js_str_fmt("%s (módulo %s)", err ? err->d : "erro de sintaxe", m->url)));
        fail(m, e);
        return;
    }
    m->script = s;
    m->state = M_PARSED;
    m->deps = js_newarr(0);
    for (int i = 0; i < s->nmreq; i++) {
        char url[1024];
        if (resolve_spec(m->url, s->mreq[i]->d, url, sizeof url)) js_arr_push(m->deps, jv_obj(get_module(url)));
        else js_arr_push(m->deps, jv_obj(bad_module(s->mreq[i]->d)));
    }
}

void js_module_fetched(jsobj *mod, const char *data, int len, int status, const char *err) {
    jsmodule *m = M(mod);
    if (!m || m->state != M_FETCHING) return;
    if (err || status >= 400 || !data) {
        fail(m, jv_obj(js_make_err(E_TYPE, js_str_fmt("Falha ao carregar o módulo %s (%s)", m->url,
                                                         err ? err : status == 404 ? "não encontrado" : "erro HTTP"))));
    } else set_source(mod, data, len);
    check_jobs();
}

/* ------------------------------------------------------------ estado do grafo */
/* 0 ainda baixando, 1 pronto, -1 erro (*errv recebe o erro) */
static int graph_status(jsobj *o, jsv *errv) {
    jsmodule *m = M(o);
    if (m->visit == visit_gen) return 1;
    m->visit = visit_gen;
    if (m->state == M_ERROR) { *errv = m->error; return -1; }
    if (m->state == M_FETCHING) return 0;
    int r = 1;
    for (u32 i = 0; m->deps && i < m->deps->alen; i++) {
        int s = graph_status(jv_o(m->deps->arr[i]), errv);
        if (s < 0) return -1;
        if (s == 0) r = 0;
    }
    return r;
}

static jsobj *dep_for(jsmodule *m, jsstr *spec) {
    for (int i = 0; i < m->script->nmreq; i++) if (js_str_eq(m->script->mreq[i], spec)) return jv_o(m->deps->arr[i]);
    return NULL;
}

/* ------------------------------------------------------------ namespaces */
NATIVE(ns_getter) {
    UNUSED_ARGS;
    switch (self->u.nat.magic) {
    case 0: { /* binding local do módulo */
        jsmodule *m = M(jv_o(self->u.nat.data));
        if (!m->env) return js_throw_err(E_REF, "Módulo ainda não ligado");
        return js_env_get(m->env, jv_s(self->u.nat.data2));
    }
    case 1: return js_getk(self->u.nat.data, jv_s(self->u.nat.data2));   /* reexportação */
    default: return self->u.nat.data;                                     /* export * as */
    }
}

static bool has_export(jsobj *o, jsstr *name, int depth);

/* nomes exportados (inclui export * recursivo, sem "default"); vetor de strings */
static void export_names(jsobj *o, jsobj *out, int depth) {
    jsmodule *m = M(o);
    if (!m->script || depth > 64) return;
    jsscript *s = m->script;
    for (int i = 0; i < s->nexports; i++) {
        jsexport *e = &s->exports[i];
        if (e->exp) {
            bool dup = false;
            for (u32 k = 0; k < out->alen; k++) if (js_str_eq(jv_s(out->arr[k]), e->exp)) dup = true;
            if (!dup) js_arr_push(out, jv_str(e->exp));
        }
    }
    for (int i = 0; i < s->nexports; i++) {
        jsexport *e = &s->exports[i];
        if (e->exp || !e->spec) continue;
        jsobj *d = dep_for(m, e->spec);
        if (!d) continue;
        jsobj *sub = js_newarr(0);
        export_names(d, sub, depth + 1);
        for (u32 j = 0; j < sub->alen; j++) {
            jsstr *nm = jv_s(sub->arr[j]);
            if (!strcmp(nm->d, "default")) continue;
            bool dup = false;
            for (u32 k = 0; k < out->alen; k++) if (js_str_eq(jv_s(out->arr[k]), nm)) dup = true;
            if (!dup) js_arr_push(out, jv_str(nm));
        }
    }
}

static bool has_export(jsobj *o, jsstr *name, int depth) {
    jsobj *names = js_newarr(0);
    export_names(o, names, depth);
    for (u32 i = 0; i < names->alen; i++) if (js_str_eq(jv_s(names->arr[i]), name)) return true;
    return false;
}

static void fill_namespace(jsobj *o) {
    jsmodule *m = M(o);
    jsscript *s = m->script;
    jsobj *ns = m->ns;
    for (int i = 0; i < s->nexports; i++) {
        jsexport *e = &s->exports[i];
        if (!e->exp) continue;
        jsobj *g = js_newnative(ns_getter, e->exp->d, 0, 0);
        if (e->local) { g->u.nat.data = jv_obj(o); g->u.nat.data2 = jv_str(e->local); }
        else {
            jsobj *d = dep_for(m, e->spec);
            if (!d) continue;
            if (e->imp && !strcmp(e->imp->d, "*")) { g->u.nat.magic = 2; g->u.nat.data = jv_obj(M(d)->ns); }
            else { g->u.nat.magic = 1; g->u.nat.data = jv_obj(M(d)->ns); g->u.nat.data2 = jv_str(e->imp); }
        }
        js_defaccessor(ns, e->exp, jv_obj(g), JS_UNDEF, 0);
    }
    /* export * from: encaminha os nomes ainda não definidos */
    for (int i = 0; i < s->nexports; i++) {
        jsexport *e = &s->exports[i];
        if (e->exp || !e->spec) continue;
        jsobj *d = dep_for(m, e->spec);
        if (!d) continue;
        jsobj *names = js_newarr(0);
        export_names(d, names, 0);
        for (u32 j = 0; j < names->alen; j++) {
            jsstr *nm = jv_s(names->arr[j]);
            if (!strcmp(nm->d, "default") || js_ownprop(ns, nm)) continue;
            jsobj *g = js_newnative(ns_getter, nm->d, 0, 1);
            g->u.nat.data = jv_obj(M(d)->ns);
            g->u.nat.data2 = jv_str(nm);
            js_defaccessor(ns, nm, jv_obj(g), JS_UNDEF, 0);
        }
    }
    js_defprop(ns, A[A_sym_toStringTag], jv_str(js_intern("Module", -1)), PF_NOENUM | PF_RO);
    ns->noext = 1;
}

/* coleta o grafo em pós-ordem e cria ambiente + namespace dos módulos ainda não ligados */
static void collect(jsobj *o, jsobj *list) {
    jsmodule *m = M(o);
    if (m->visit == visit_gen) return;
    m->visit = visit_gen;
    for (u32 i = 0; m->deps && i < m->deps->alen; i++) collect(jv_o(m->deps->arr[i]), list);
    if (m->state == M_PARSED) {
        m->env = js_newenv(J.realm->glex, 8);
        m->ns = js_newobj(NULL);
        js_arr_push(list, jv_obj(o));
    }
}

static bool link_graph(jsobj *root, jsv *errv) {
    jsobj *list = js_newarr(0);
    visit_gen++;
    collect(root, list);
    for (u32 i = 0; i < list->alen; i++) fill_namespace(jv_o(list->arr[i]));
    for (u32 i = 0; i < list->alen; i++) {
        jsobj *o = jv_o(list->arr[i]);
        jsmodule *m = M(o);
        jsscript *s = m->script;
        for (int k = 0; k < s->nimports; k++) {
            jsimport *im = &s->imports[k];
            jsobj *d = dep_for(m, im->spec);
            if (!d) continue;
            if (!im->imp) { js_env_decl(m->env, im->local, jv_obj(M(d)->ns), VF_CONST | VF_LEX); continue; }
            if (!has_export(d, im->imp, 0)) {
                *errv = jv_obj(js_make_err(E_SYNTAX, js_str_fmt("O módulo %s não exporta '%s' (importado por %s)", M(d)->url, im->imp->d, m->url)));
                for (u32 j = 0; j < list->alen; j++) fail(M(jv_o(list->arr[j])), *errv);
                return false;
            }
            jsv ref[2] = {jv_obj(M(d)->ns), jv_str(im->imp)};
            js_env_decl(m->env, im->local, jv_obj(js_arr_from(ref, 2)), VF_CONST | VF_LEX | VF_REF);
        }
        m->state = M_LINKED;
    }
    return true;
}


/* ECMA-262 16.2.1.5.3 (simplificado): um módulo com await no nível superior roda numa corrotina async; quem
   depende dele espera a promessa (evaluate devolve 2 e o job é refeito quando ela se resolve) */
NATIVE(tla_body) {
    UNUSED_ARGS;
    jsmodule *m = M(jv_o(self->u.nat.data));
    return js_run_module(m->script, m->env);
}

NATIVE(tla_settled) {
    UNUSED_ARGS;
    jsmodule *m = M(jv_o(self->u.nat.data));
    if (m->state == M_ASYNC) {
        if (self->u.nat.magic) {
            jsstr *saved = J.srcname;
            J.srcname = m->script->name;
            js_throw(ARG(0));
            js_report_exception();
            J.srcname = saved;
            fail(m, ARG(0));
        } else m->state = M_DONE;
    }
    check_jobs();
    return JS_UNDEF;
}

static int evaluate(jsobj *o, jsv *errv) {
    jsmodule *m = M(o);
    if (m->state == M_ERROR) { *errv = m->error; return 0; }
    if (m->state == M_ASYNC) return 2;
    if (m->state == M_DONE) return 1;
    if (m->state == M_EVALUATING && m->visit == visit_gen) return 1;   /* ciclo */
    m->state = M_EVALUATING;
    m->visit = visit_gen;
    for (u32 i = 0; m->deps && i < m->deps->alen; i++) {
        int r = evaluate(jv_o(m->deps->arr[i]), errv);
        if (r == 0) { fail(m, *errv); return 0; }
        if (r == 2) return 2;   /* volta a este módulo quando a dependência assíncrona terminar */
    }
    J.interrupted = false;
    js_set_budget(JS_TASK_MS);
    if (m->script->has_tla) {
        jsobj *body = js_newnative(tla_body, "", 0, 0);
        body->u.nat.data = jv_obj(o);
        js_push_root(jv_obj(body));
        jsv pv = js_async_native(body);
        js_pop_roots(1);
        if (pv == JS_EXC) { jsv e = js_catch(); fail(m, e); *errv = e; return 0; }
        m->state = M_ASYNC;
        jsobj *ok = js_newnative(tla_settled, "", 1, 0), *bad = js_newnative(tla_settled, "", 1, 1);
        ok->u.nat.data = bad->u.nat.data = jv_obj(o);
        js_promise_then(jv_o(pv), jv_obj(ok), jv_obj(bad));
        return m->state == M_DONE ? 1 : m->state == M_ERROR ? (*errv = m->error, 0) : 2;
    }
    jsv r = js_run_module(m->script, m->env);
    if (r == JS_EXC) {
        jsv e = js_catch();
        /* informa no console como um erro de script */
        jsstr *saved = J.srcname;
        J.srcname = m->script->name;
        js_throw(e);
        js_report_exception();
        J.srcname = saved;
        fail(m, e);
        *errv = e;
        return 0;
    }
    m->state = M_DONE;
    return 1;
}

/* ------------------------------------------------------------ jobs: [raiz, promessa|null, estado] */
static void check_jobs(void) {
    jsobj *jobs = J.realm->modjobs;
    if (!jobs) return;
    for (u32 i = 0; i < jobs->alen; i++) {
        jsobj *job = jv_o(jobs->arr[i]);
        int js0 = (int)jv_n(job->arr[2]);
        if (js0 != 0 && js0 != 3) continue;   /* 3: avaliação esperando um await no topo */
        jsobj *root = jv_o(job->arr[0]);
        jsv err = JS_UNDEF;
        visit_gen++;
        int st = graph_status(root, &err);
        if (st == 0) continue;
        job->arr[2] = jv_int(2);   /* em andamento: chamadas reentrantes não o processam de novo */
        int ev = 0;
        if (st > 0 && link_graph(root, &err)) { visit_gen++; ev = evaluate(root, &err); }
        if (ev == 2) { job->arr[2] = jv_int(3); jobs = J.realm->modjobs; continue; }   /* espera um await no topo */
        bool ok = ev == 1;
        job->arr[2] = jv_int(ok ? 1 : -1);
        if (jv_isobj(job->arr[1])) {
            jsobj *pr = jv_o(job->arr[1]);
            if (ok) js_promise_resolve(pr, jv_obj(M(root)->ns));
            else js_promise_reject(pr, err);
        } else if (!ok && st < 0) {
            /* <script type="module"> cujo grafo falhou ao carregar */
            jsstr *s = js_exc_string(err);
            char b[600];
            snprintf(b, sizeof b, "Uncaught %s", s ? s->d : "erro de módulo");
            js_console_log(3, b);
        }
        jobs = J.realm->modjobs;
    }
    /* remove os concluídos sem promessa pendente de leitura (mantém os de script até serem consultados) */
}

static jsv add_job(jsobj *root, jsobj *promise) {
    registry();
    jsv v[3] = {jv_obj(root), promise ? jv_obj(promise) : JS_NULL, jv_int(0)};
    jsobj *job = js_arr_from(v, 3);
    js_arr_push(J.realm->modjobs, jv_obj(job));
    check_jobs();
    return jv_obj(job);
}

static void base_url(char *out, int cap) {
    jsscript *s = js_cur_script();
    if (s && s->is_module && s->name) { strncpy(out, s->name->d, (usize)cap - 1); out[cap - 1] = 0; return; }
    const char *b = js_page_base(J.realm->page);
    strncpy(out, b ? b : "", (usize)cap - 1);
    out[cap - 1] = 0;
}

jsv js_dynamic_import(jsv spec) {
    jsobj *p = js_promise_new();
    jsstr *s = js_tostr(spec);
    if (!s) { js_promise_reject(p, js_catch()); return jv_obj(p); }
    if (!J.realm->page) { js_promise_reject(p, jv_obj(js_make_err(E_TYPE, js_strz("import() exige uma página")))); return jv_obj(p); }
    char base[1024], url[1024];
    base_url(base, sizeof base);
    if (resolve_spec(base, s->d, url, sizeof url)) add_job(get_module(url), p);
    else add_job(bad_module(s->d), p);
    return jv_obj(p);
}

jsv js_module_start_script(struct js_page *p, const char *url, const char *inline_src, int len) {
    (void)p;
    jsobj *root;
    if (inline_src) {
        static int counter;
        char u[1100];
        snprintf(u, sizeof u, "%s", url);
        jsprop *ex = js_ownprop(registry(), js_strz(u));
        if (ex) snprintf(u, sizeof u, "%s#modulo-inline-%d", url, ++counter);
        root = new_module(u);
        /* imports relativos a partir da URL da página */
        strncpy(M(root)->url, url, sizeof M(root)->url - 1);
        set_source(root, inline_src, len);
    } else root = get_module(url);
    return add_job(root, NULL);
}

int js_module_job_state(jsv job) {
    if (!jv_isobj(job)) return 1;
    int s = (int)jv_n(jv_o(job)->arr[2]);
    /* 3: o grafo já começou a ser avaliado (await no topo pendente): para o <script>, já "rodou" (HTML 8.1.4.4) */
    return s == 2 ? 0 : s == 3 ? 1 : s;
}

jsv js_import_meta(void) {
    jsscript *s = js_cur_script();
    if (!s || !s->is_module) return js_throw_err(E_SYNTAX, "import.meta só é válido em módulos");
    jsobj *o = js_newobj(J.realm->p_object);
    js_defn(o, "url", jv_str(s->name), 0);
    return jv_obj(o);
}
