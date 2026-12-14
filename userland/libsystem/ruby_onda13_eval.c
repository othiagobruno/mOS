/*
 * mOS libSystem — Ruby.framework (onda 13): o avaliador da árvore de ruby_onda13_parse.c. Percorre os nós
 * direto (sem bytecode), com frames e tags de ruby_onda13_vm.c: break/next/redo/retry/return e as exceções são
 * saltos (_longjmp) até a tag que os espera. Aqui ficam também a chamada de métodos Ruby (rb13_call_iseq, com a
 * ligação completa de parâmetros: obrigatórios, opcionais, *resto, pós, palavras-chave e &bloco), a execução
 * de blocos (rb13_eval_yield), define_method (rb13_eval_bmethod), eval de string e Binding, instance_eval /
 * class_eval / *_exec, a classe Proc, require/load/$LOADED_FEATURES, at_exit/END e as funções públicas
 * rb_eval_string*, rb_require*, rb_load*, rb_provide*, rb_feature_provided, rb_binding_new, rb_set_end_proc e
 * rb_exec_end_proc. Código original do mOS.
 */
#include "ruby_onda13_node.h"

extern VALUE rb_cProc, rb_eLocalJumpError, rb_eLoadError, rb_eSyntaxError, rb_eNoMethodError, rb_eNameError;
extern VALUE rb_cMethod;
extern ID rb13_id_eqq, rb13_id_call, rb13_id_each, rb13_id_method_added, rb13_id_singleton_method_added, rb13_id_to_proc,
    rb13_id_not;
VALUE rb13_cur_self(void);
VALUE rb13_ivar_lookup(VALUE obj, ID id, VALUE undef);
VALUE rb13_gvar_get(ID id);
VALUE rb13_gvar_set(ID id, VALUE v);
int rb13_gvar_defined(ID id);
VALUE rb13_const_lookup(VALUE mod, ID id, int recurse, int exclude_object, int *found);
VALUE rb_reg_match_pre(VALUE m);
VALUE rb_reg_match_post(VALUE m);
VALUE rb_reg_match_last(VALUE m);
VALUE rb_define_module_id_under(VALUE outer, ID id);
VALUE rb_define_class_id_under(VALUE outer, ID id, VALUE super);
void rb_alias(VALUE klass, ID alias, ID orig);
void rb_alias_variable(ID a, ID b);
void rb_undef(VALUE klass, ID mid);
VALUE rb_enc_from_encoding(rb_encoding *enc);
VALUE rb_autoload_p(VALUE mod, ID id);
VALUE rb_proc_lambda_p(VALUE proc);
int rb_proc_arity(VALUE proc);
VALUE rb13_backtrace_ary(int skip);
void *dlopen(const char *p, int m);
void rb_define_virtual_variable(const char *name, VALUE (*getter)(), void (*setter)());
size_t rb_hash_size_num(VALUE h);
VALUE rb_class_superclass(VALUE k);
static int eval_const_defined(VALUE mod, ID id) {
    int found;
    rb13_const_lookup(mod, id, 1, 1, &found);
    return found;
}
void *dlsym(void *h, const char *s);
char *dlerror(void);

static VALUE top_cref;          /* IMEMO_CREF(Object, 0) */
static VALUE toplevel_binding;
VALUE rb_cBinding;
VALUE rb13_loaded_features, rb13_load_path;
const char *rb13_script_name;
static VALUE loading_now;       /* features em carga (require circular) */
static ID id_star, id_dstar, id_backquote, id_names, id_aref, id_exit_value, id_reason;

/* ------------------------------------------------------------------ contexto */
typedef struct ectx {
    rb13_frame_t *f;
    VALUE loop_tag;        /* while/until mais interno no escopo atual; Qnil fora */
    VALUE next_tag;        /* next do bloco em execução */
    VALUE break_tag;       /* break do bloco (a chamada que o recebeu) */
    VALUE ret_tag;         /* return */
    VALUE retry_tag;       /* retry dentro de rescue */
    rb13_block_t *blk;     /* bloco em execução (frame de origem) */
    rb13_frame_t *mframe;  /* frame do método (super/zsuper) quando é o próprio */
    int lambda;
} ectx;
static VALUE ev(rnode *n, ectx *c);
static void assign(rnode *lhs, VALUE v, ectx *c);

static int frame_active(VALUE tag) {
    for (rb13_frame_t *f = rb13_th->cfp; f; f = f->prev) if (f->tag == tag) return 1;
    return 0;
}
static int break_target_active(VALUE t) {
    for (rb13_tag_t *x = rb13_th->tag; x; x = x->prev) if (x->state == 0 && x->target == t) return 1;
    return 0;
}
static rb13_frame_t *method_frame(ectx *c) {
    if (c->mframe) return c->mframe;
    if (c->blk && c->blk->home && frame_active(c->blk->home_tag)) return c->blk->home;
    return NULL;
}
static void localjump(const char *msg, VALUE val, const char *reason) __attribute__((noreturn));
static void localjump(const char *msg, VALUE val, const char *reason) {
    VALUE e = rb_exc_new_cstr(rb_eLocalJumpError, msg);
    rb_ivar_set(e, id_exit_value, val);
    rb_ivar_set(e, id_reason, rb_id2sym(rb_intern(reason)));
    rb_exc_raise(e);
}

/* ------------------------------------------------------------------ cref e ambientes */
VALUE rb13_cref_new(VALUE klass, VALUE next) { return rb13_imemo_new(IMEMO_CREF, klass, next ? next : 0, 0, 0); }
VALUE rb13_cref_klass(VALUE cref) { return cref && !NIL_P(cref) ? RIMEMO(cref)->a : rb_cObject; }
static VALUE env_new3(long n, VALUE up, VALUE names) {
    VALUE *vars = malloc(sizeof(VALUE) * (size_t)(n > 0 ? n : 1));
    for (long i = 0; i < n; i++) vars[i] = Qnil;
    return rb13_imemo_new(IMEMO_ENV, (VALUE)vars, (VALUE)n, up ? up : 0, names);
}
VALUE rb13_env_new(int n, VALUE up) { return env_new3(n, NIL_P(up) ? 0 : up, Qnil); }
VALUE rb13_env_names_chain(VALUE env) {
    VALUE a = rb_ary_new();
    for (VALUE e = env; e && !NIL_P(e); e = RIMEMO(e)->c) {
        VALUE nm = RIMEMO(e)->d;
        rb_ary_push(a, nm && !NIL_P(nm) ? nm : rb_ary_new());
    }
    return a;
}
static inline VALUE *lvar_slot(ectx *c, rnode *n) {
    VALUE e = c->f->env;
    for (long d = n->m; d > 0; d--) e = RIMEMO(e)->c;
    return &((VALUE *)RIMEMO(e)->a)[n->n];
}
static VALUE cvar_base(ectx *c) {
    VALUE k = rb13_cref_klass(c->f->cref);
    return k;
}

/* ------------------------------------------------------------------ argumentos */
typedef struct { VALUE buf[16]; VALUE *p; int n, cap; volatile VALUE ary; rb13_block_t blk; rb13_block_t *bp; } argbuf;
static void ab_init(argbuf *a) { a->p = a->buf; a->n = 0; a->cap = 16; a->ary = 0; a->bp = NULL; }
static void ab_push(argbuf *a, VALUE v) {
    if (a->n == a->cap) {
        if (!a->ary) {
            a->ary = rb_ary_new_from_values(a->n, a->p);
        }
        rb_ary_push(a->ary, v);
        a->n++;
        a->p = RARRAY_PTR(a->ary);
        a->cap = a->n;
        return;
    }
    if (a->ary) { rb_ary_push(a->ary, v); a->n++; a->p = RARRAY_PTR(a->ary); a->cap = a->n; return; }
    a->p[a->n++] = v;
}
static VALUE splat_value(VALUE v) {
    if (NIL_P(v)) return rb_ary_new();
    VALUE a = rb_check_array_type(v);
    if (!NIL_P(a)) return a;
    if (rb_respond_to(v, rb13_id_to_a)) {
        a = rb_funcall(v, rb13_id_to_a, 0);
        if (!NIL_P(a)) {
            if (SPECIAL_CONST_P(a) || BUILTIN_TYPE(a) != T_ARRAY)
                rb_raise(rb_eTypeError, "can't convert %s to Array (%s#to_a gives %s)", rb_obj_classname(v), rb_obj_classname(v), rb_obj_classname(a));
            return a;
        }
    }
    return rb_ary_new_from_values(1, &v);
}
static void block_from_value(argbuf *a, VALUE v) {
    if (NIL_P(v)) { a->bp = NULL; return; }
    memset(&a->blk, 0, sizeof a->blk);
    if (SYMBOL_P(v)) {
        a->blk.kind = BLK_SYM;
        a->blk.sym = rb_sym2id(v);
        a->blk.lambda = 1;
        a->blk.break_tag = Qnil;
        a->bp = &a->blk;
        return;
    }
    if (!RTEST(rb_obj_is_proc(v))) {
        VALUE p = rb_check_funcall(v, rb13_id_to_proc, 0, NULL);
        if (p == Qundef || NIL_P(p) || !RTEST(rb_obj_is_proc(p)))
            rb_raise(rb_eTypeError, "wrong argument type %s (expected Proc)", rb_obj_classname(v));
        v = p;
    }
    a->blk.kind = BLK_PROC;
    a->blk.proc = v;
    a->blk.lambda = -1;
    a->blk.break_tag = Qnil;
    a->bp = &a->blk;
}
static VALUE ev_hash(rnode *n, ectx *c);
static void build_args(rnode *list, ectx *c, argbuf *a) {
    ab_init(a);
    for (rnode *e = list; e; e = e->next) {
        switch (e->type) {
        case N_SPLAT: {
            VALUE ar = splat_value(ev(e->a, c));
            for (long i = 0; i < RARRAY_LEN(ar); i++) ab_push(a, RARRAY_AREF(ar, i));
            break;
        }
        case N_BLOCK_PASS: block_from_value(a, ev(e->a, c)); break;
        case N_HASH:
            if (e->n == 1) {
                VALUE h = ev_hash(e, c);
                /* f(**{}) não passa argumento */
                int only_dsplat = 1;
                for (rnode *x = e->a; x; x = x->next) if (x->type != N_DSPLAT) { only_dsplat = 0; break; }
                if (only_dsplat && rb_hash_size_num(h) == 0) break;
                ab_push(a, h);
                break;
            }
            ab_push(a, ev(e, c));
            break;
        default: ab_push(a, ev(e, c));
        }
    }
}

/* ------------------------------------------------------------------ blocos */
static void make_block(rb13_block_t *b, rnode *it, ectx *c) {
    memset(b, 0, sizeof *b);
    b->kind = BLK_NODE;
    b->node = it;
    b->self = c->f->self;
    b->env = c->f->env;
    b->cref = c->f->cref;
    if (c->mframe) {
        b->home = c->mframe;
        b->home_tag = c->mframe->tag;
        b->klass = c->mframe->klass;
        b->mid = c->mframe->mid;
    } else if (c->blk && !c->lambda) {
        b->home = c->blk->home;
        b->home_tag = c->blk->home_tag;
        b->klass = c->blk->klass;
        b->mid = c->blk->mid;
    } else if (c->lambda) {
        b->home = c->f;
        b->home_tag = c->f->tag;
        b->klass = c->f->klass;
        b->mid = c->f->mid;
    } else {
        b->home = c->f;
        b->home_tag = c->f->tag;
        b->klass = Qnil;
        b->mid = 0;
    }
    b->outer_blk = c->f->blk;
    b->lambda = 0;
    b->break_tag = rb13_new_tag_id();
}
typedef struct { VALUE recv; ID mid; int argc; const VALUE *argv; int scope; rb_me_t *me; VALUE defc; } callinfo;
static VALUE invoke(callinfo *ci, rb13_block_t *blk) {
    if (ci->me) return rb13_call_me(ci->recv, ci->mid, ci->me, ci->defc, ci->argc, ci->argv, blk);
    return rb13_call(ci->recv, ci->mid, ci->argc, ci->argv, blk, ci->scope);
}
static VALUE invoke_literal_block(callinfo *ci, rnode *it, ectx *c) {
    rb13_block_t b;
    make_block(&b, it, c);
    volatile VALUE bt = b.break_tag;
    rb13_tag_t tag;
    volatile VALUE r = Qnil;
    RB13_PUSH_TAG(tag);
    tag.target = bt;
    int st = RB13_EXEC_TAG(tag);
    if (st == 0) r = invoke(ci, &b);
    RB13_POP_TAG(tag);
    if (st == TAG_BREAK && tag.target == bt) return tag.val;
    if (st) rb13_jump(st, tag.val, tag.target);
    return r;
}

/* ------------------------------------------------------------------ parâmetros */
static int kw_unknown_i(VALUE k, VALUE v, VALUE arg) {
    (void)v;
    rb_ary_push(arg, k);
    return ST_CONTINUE;
}
static void set_param(rparam *r, VALUE v, VALUE *vars, ectx *c) {
    if (r->masgn) assign(r->masgn, v, c);
    else vars[r->idx] = v;
}
static void bind_params(rargs *ra, ectx *c, int argc, const VALUE *argv, rb13_block_t *blk, VALUE blockarg, int strict,
                        int is_proc) {
    VALUE *vars = (VALUE *)RIMEMO(c->f->env)->a;
    if (!ra) {
        if (strict && argc != 0) rb_error_arity(argc, 0, 0);
        return;
    }
    int npre = ra->npre, nopt = ra->nopt, npost = ra->npost, req = npre + npost;
    volatile VALUE keep = Qnil;
    const VALUE *av = argv;
    int ac = argc;
    if (is_proc && !strict && ac == 1 &&
        (npre + npost + nopt > 1 || (ra->rest >= 0 && npre + npost + nopt > 0) || ra->excessed_comma ||
         (npre + npost + nopt == 1 && ra->nkw > 0 && 0))) {
        VALUE a = rb_check_array_type(av[0]);
        if (!NIL_P(a)) {
            keep = a;
            av = RARRAY_PTR(a);
            ac = (int)RARRAY_LEN(a);
        }
    }
    int takes_kw = ra->nkw > 0 || (ra->kwrest >= 0);
    VALUE kwh = Qnil;
    if (takes_kw && ac > 0 && ac > req && !SPECIAL_CONST_P(av[ac - 1]) && BUILTIN_TYPE(av[ac - 1]) == T_HASH) {
        kwh = rb_hash_dup(av[ac - 1]);
        ac--;
    }
    if (strict) {
        if (ac < req || (ra->rest < 0 && ac > req + nopt)) {
            if (!NIL_P(kwh) && ra->nkw == 0 && ra->kwrest < 0) ac++;
            rb_error_arity(ac, req, ra->rest >= 0 ? -1 : req + nopt);
        }
    }
    int i;
    if (ac >= req) {
        for (i = 0; i < npre; i++) set_param(&ra->pre[i], av[i], vars, c);
        int mid = ac - req;
        int nused = mid < nopt ? mid : nopt;
        for (int k = 0; k < npost; k++) set_param(&ra->post[k], av[ac - npost + k], vars, c);
        for (int k = 0; k < nopt; k++) {
            if (k < nused) vars[ra->opt[k].idx] = av[npre + k];
            else vars[ra->opt[k].idx] = ra->opt[k].dflt ? ev(ra->opt[k].dflt, c) : Qnil;
        }
        if (ra->rest >= 0) vars[ra->rest] = rb_ary_new_from_values(mid - nused, av + npre + nused);
    } else {
        /* só proc: completa com nil */
        int p = 0;
        for (i = 0; i < npre; i++) set_param(&ra->pre[i], p < ac ? av[p++] : Qnil, vars, c);
        for (int k = 0; k < npost; k++) set_param(&ra->post[k], p < ac ? av[p++] : Qnil, vars, c);
        for (int k = 0; k < nopt; k++) vars[ra->opt[k].idx] = ra->opt[k].dflt ? ev(ra->opt[k].dflt, c) : Qnil;
        if (ra->rest >= 0) vars[ra->rest] = rb_ary_new();
    }
    if (takes_kw) {
        if (NIL_P(kwh)) kwh = rb_hash_new();
        VALUE missing = Qnil;
        for (int k = 0; k < ra->nkw; k++) {
            rparam *r = &ra->kw[k];
            VALUE key = rb_id2sym(r->name);
            VALUE v = rb_hash_lookup2(kwh, key, Qundef);
            if (v != Qundef) {
                rb_hash_delete(kwh, key);
                vars[r->idx] = v;
            } else if (r->dflt) vars[r->idx] = ev(r->dflt, c);
            else {
                if (NIL_P(missing)) missing = rb_ary_new();
                rb_ary_push(missing, key);
            }
        }
        if (!NIL_P(missing)) {
            VALUE s = rb_ary_join(rb_funcall(missing, rb_intern("map"), 0), Qnil);
            (void)s;
            VALUE names = rb_str_new(0, 0);
            for (long j = 0; j < RARRAY_LEN(missing); j++) {
                if (j) rb_str_cat(names, ", ", 2);
                rb_str_append(names, rb_sym2str(RARRAY_AREF(missing, j)));
            }
            rb_raise(rb_eArgError, "missing keyword%s: %s", RARRAY_LEN(missing) > 1 ? "s" : "", RSTRING_PTR(rb13_str_cstr(names)));
        }
        if (ra->kwrest >= 0) vars[ra->kwrest] = kwh;
        else if (rb_hash_size_num(kwh) > 0) {
            if (!strict) {
                /* proc: sobras de palavra-chave são ignoradas */
            } else {
                VALUE ks = rb_ary_new();
                rb_hash_foreach(kwh, kw_unknown_i, ks);
                VALUE names = rb_str_new(0, 0);
                for (long j = 0; j < RARRAY_LEN(ks); j++) {
                    if (j) rb_str_cat(names, ", ", 2);
                    rb_str_append(names, rb_inspect(RARRAY_AREF(ks, j)));
                }
                rb_raise(rb_eArgError, "unknown keyword%s: %s", RARRAY_LEN(ks) > 1 ? "s" : "", RSTRING_PTR(rb13_str_cstr(names)));
            }
        }
    }
    if (ra->block >= 0) {
        if (!NIL_P(blockarg) && blockarg) vars[ra->block] = blockarg;
        else if (blk) vars[ra->block] = rb13_proc_new_from_block(blk, blk->kind == BLK_PROC ? rb13_proc_lambda(blk->proc) : 0);
        else vars[ra->block] = Qnil;
    }
    (void)keep;
}

/* ------------------------------------------------------------------ chamadas de método Ruby */
VALUE rb13_call_iseq(VALUE self, rb_me_t *me, VALUE defc, int argc, const VALUE *argv, rb13_block_t *blk) {
    rnode *def = me->def;
    rnode *sc = def->a;
    rb13_frame_t f;
    rb13_push_frame(&f, self, me->name, FR_METHOD);
    f.me = me;
    f.klass = defc;
    f.blk = blk;
    f.argc = argc;
    f.argv = argv;
    f.cref = me->proc && !NIL_P(me->proc) ? me->proc : top_cref;
    f.file = def->file;
    f.line = def->line;
    f.env = env_new3(sc->n, 0, sc->v);
    ectx c;
    memset(&c, 0, sizeof c);
    c.f = &f;
    c.loop_tag = c.next_tag = c.break_tag = c.retry_tag = Qnil;
    c.ret_tag = f.tag;
    c.mframe = &f;
    rb13_check_ints();
    if (rb13_event_mask & 0x08) rb13_exec_event_hooks(0x08, self, me->name, me->owner, Qnil);
    rb13_tag_t tag;
    volatile VALUE r = Qnil;
    RB13_PUSH_TAG(tag);
    int st = RB13_EXEC_TAG(tag);
    if (st == 0) {
        bind_params((rargs *)sc->x, &c, argc, argv, blk, Qnil, 1, 0);
        r = ev(sc->a, &c);
    } else if (st == TAG_RETURN && tag.target == f.tag) {
        r = tag.val;
        st = 0;
    }
    RB13_POP_TAG(tag);
    if (st) rb13_jump(st, tag.val, tag.target);
    if (rb13_event_mask & 0x10) rb13_exec_event_hooks(0x10, self, me->name, me->owner, r);
    rb13_pop_frame(&f);
    return r;
}

/* executa um bloco de nó; me != NULL quando é corpo de define_method */
static VALUE yield_node(rb13_block_t *b, int argc, const VALUE *argv, VALUE blockarg, VALUE self, int use_self, int lambda,
                        rb_me_t *me, ID mid, VALUE defc, int extra_flags, rb13_block_t *passed) {
    rnode *it = b->node;
    rb13_frame_t f;
    rb13_push_frame(&f, use_self ? self : b->self, me ? mid : b->mid, FR_BLOCK | (lambda ? FR_LAMBDA : 0) | extra_flags);
    f.me = me;
    f.klass = me ? defc : b->klass;
    f.blk = b->outer_blk;
    f.cur_blk = b;
    f.cref = b->cref ? b->cref : top_cref;
    f.file = it->file;
    f.line = it->line;
    f.argc = argc;
    f.argv = argv;
    f.env = it->m == ITER_FOR ? b->env : env_new3(it->n, b->env, it->v);
    ectx c;
    memset(&c, 0, sizeof c);
    c.f = &f;
    c.loop_tag = c.retry_tag = Qnil;
    c.next_tag = f.tag;
    c.blk = b;
    c.lambda = lambda;
    c.mframe = me ? &f : NULL;
    if (lambda) { c.break_tag = f.tag; c.ret_tag = f.tag; }
    else { c.break_tag = b->break_tag; c.ret_tag = b->home_tag; }
    if (rb13_event_mask & 0x100) rb13_exec_event_hooks(0x100, f.self, f.mid, f.klass, Qnil);
    rb13_tag_t tag;
    volatile VALUE r = Qnil;
    volatile int bound = 0;
    RB13_PUSH_TAG(tag);
    int st;
    for (;;) {
        st = RB13_EXEC_TAG(tag);
        if (st == 0) {
            if (!bound) {
                bound = 1;
                if (it->m == ITER_FOR) {
                    VALUE v = argc == 1 ? argv[0] : rb_ary_new_from_values(argc, argv);
                    if (it->b) assign(it->b, v, &c);
                } else bind_params((rargs *)it->x, &c, argc, argv, passed, blockarg, lambda, 1);
            }
            r = it->a ? ev(it->a, &c) : Qnil;
            break;
        }
        if (st == TAG_NEXT && tag.target == f.tag) { r = tag.val; st = 0; break; }
        if (lambda && (st == TAG_RETURN || st == TAG_BREAK) && tag.target == f.tag) { r = tag.val; st = 0; break; }
        if (st == TAG_REDO && tag.target == f.tag) {
            rb13_th->cfp = tag.frame;
            tag.state = 0;
            continue;
        }
        break;
    }
    RB13_POP_TAG(tag);
    if (st) rb13_jump(st, tag.val, tag.target);
    if (rb13_event_mask & 0x200) rb13_exec_event_hooks(0x200, f.self, f.mid, f.klass, r);
    rb13_pop_frame(&f);
    return r;
}
VALUE rb13_eval_yield(rb13_block_t *b, int argc, const VALUE *argv, VALUE blockarg, VALUE self, int use_self, int lambda) {
    rb13_check_ints();
    return yield_node(b, argc, argv, blockarg, self, use_self, lambda, NULL, 0, 0, 0, NULL);
}
VALUE rb13_eval_bmethod(VALUE self, rb_me_t *me, ID mid, VALUE defc, int argc, const VALUE *argv, rb13_block_t *blk) {
    VALUE proc = me->proc;
    rb13_block_t *pb = rb13_proc_block(proc);
    if (pb->kind == BLK_NODE) {
        VALUE ba = blk ? rb13_proc_new_from_block(blk, blk->kind == BLK_PROC ? rb13_proc_lambda(blk->proc) : 0) : Qnil;
        return yield_node(pb, argc, argv, ba, self, 1, 1, me, mid, defc, FR_METHOD, blk);
    }
    return rb13_proc_call_args(proc, argc, argv, blk);
}

/* ------------------------------------------------------------------ literais */
static VALUE ev_dstr(rnode *parts, ectx *c) {
    VALUE s = rb_str_new(0, 0);
    rb13_enc_set_idx(s, ENCI_UTF8);
    for (rnode *x = parts; x; x = x->next) {
        if (x->type == N_STR) { rb_str_append(s, x->v); continue; }
        VALUE v = x->type == N_SEQ ? (x->a ? ev(x->a, c) : Qnil) : ev(x, c);
        if (!STRING_P(v)) v = rb_obj_as_string(v);
        rb_str_append(s, v);
    }
    return s;
}
static VALUE ev_array(rnode *list, ectx *c) {
    VALUE a = rb_ary_new();
    for (rnode *e = list; e; e = e->next) {
        if (e->type == N_SPLAT) {
            VALUE x = splat_value(ev(e->a, c));
            rb_ary_cat(a, RARRAY_PTR(x), RARRAY_LEN(x));
        } else rb_ary_push(a, ev(e, c));
    }
    return a;
}
static int hash_merge_i(VALUE k, VALUE v, VALUE h) { rb_hash_aset(h, k, v); return ST_CONTINUE; }
static VALUE ev_hash(rnode *n, ectx *c) {
    VALUE h = rb_hash_new();
    for (rnode *e = n->a; e;) {
        if (e->type == N_DSPLAT) {
            VALUE x = ev(e->a, c);
            if (!NIL_P(x)) {
                VALUE hh = rb_convert_type(x, T_HASH, "Hash", "to_hash");
                rb_hash_foreach(hh, hash_merge_i, h);
            }
            e = e->next;
            continue;
        }
        VALUE k = ev(e, c);
        VALUE v = e->next ? ev(e->next, c) : Qnil;
        rb_hash_aset(h, k, v);
        e = e->next ? e->next->next : NULL;
    }
    return h;
}

/* ------------------------------------------------------------------ atribuição */
static void masgn(rnode *m, VALUE val, ectx *c) {
    VALUE ary = rb_check_array_type(val);
    if (NIL_P(ary)) ary = rb_ary_new_from_values(1, &val);
    volatile VALUE keep = ary;
    long len = RARRAY_LEN(ary), npre = 0, npost = 0;
    for (rnode *x = m->a; x; x = x->next) npre++;
    for (rnode *x = m->c; x; x = x->next) npost++;
    long i = 0;
    for (rnode *x = m->a; x; x = x->next, i++) assign(x, i < len ? RARRAY_AREF(ary, i) : Qnil, c);
    if (m->b) {
        long from = npre, to = len - npost;
        VALUE rest = to > from ? rb_ary_subseq(ary, from, to - from) : rb_ary_new();
        if (m->b->a) assign(m->b->a, rest, c);
    }
    long start = len - npost > npre ? len - npost : npre;
    long k = 0;
    for (rnode *x = m->c; x; x = x->next, k++) {
        long idx = start + k;
        assign(x, idx < len ? RARRAY_AREF(ary, idx) : Qnil, c);
    }
    (void)keep;
}
static VALUE cdecl_base(rnode *lhs, ectx *c) {
    if (!lhs->b) return rb13_cref_klass(c->f->cref);
    if (lhs->b->type == N_COLON3) return rb_cObject;
    VALUE b = ev(lhs->b, c);
    if (SPECIAL_CONST_P(b) || (BUILTIN_TYPE(b) != T_CLASS && BUILTIN_TYPE(b) != T_MODULE))
        rb_raise(rb_eTypeError, "%s is not a class/module", RSTRING_PTR(rb_inspect(b)));
    return b;
}
static VALUE attrasgn(rnode *lhs, VALUE v, ectx *c) {
    VALUE recv = ev(lhs->a, c);
    if ((lhs->n & CF_SAFE) && NIL_P(recv)) return Qnil;
    argbuf ab;
    build_args(lhs->b, c, &ab);
    ab_push(&ab, v);
    rb13_call(recv, lhs->id, ab.n, ab.p, ab.bp, (lhs->n & CF_SELF) ? CALL_FCALL : CALL_PUBLIC);
    return v;
}
static void assign(rnode *lhs, VALUE v, ectx *c) {
    switch (lhs->type) {
    case N_LASGN: *lvar_slot(c, lhs) = v; break;
    case N_IASGN: rb_ivar_set(c->f->self, lhs->id, v); break;
    case N_GASGN: rb13_gvar_set(lhs->id, v); break;
    case N_CVASGN: rb_cvar_set(cvar_base(c), lhs->id, v); break;
    case N_CDECL: rb_const_set(cdecl_base(lhs, c), lhs->id, v); break;
    case N_ATTRASGN: attrasgn(lhs, v, c); break;
    case N_MASGN: masgn(lhs, v, c); break;
    case N_SPLAT: if (lhs->a) assign(lhs->a, splat_value(v), c); break;
    default: rb_raise(rb_eSyntaxError, "can't assign to this expression");
    }
}

/* ------------------------------------------------------------------ constantes e defined? */
static int const_defined_lex(VALUE cref, ID id) {
    int found;
    for (VALUE cc = cref; cc && !NIL_P(cc); cc = RIMEMO(cc)->b) {
        if (!RIMEMO(cc)->b) break;
        rb13_const_lookup(RIMEMO(cc)->a, id, 0, 0, &found);
        if (found) return 1;
    }
    VALUE k = rb13_cref_klass(cref);
    return rb_const_defined(k, id) || rb_const_defined(rb_cObject, id);
}
typedef struct { rnode *n; ectx *c; } evarg;
static VALUE ev_protect_i(VALUE a) { evarg *x = (evarg *)a; return ev(x->n, x->c); }
static VALUE try_ev(rnode *n, ectx *c, int *ok) {
    evarg x = {n, c};
    int st = 0;
    VALUE err = rb13_th->errinfo;
    VALUE v = rb_protect(ev_protect_i, (VALUE)&x, &st);
    if (st) {
        rb13_th->errinfo = err;
        *ok = 0;
        return Qnil;
    }
    *ok = 1;
    return v;
}
static VALUE dstr(const char *s) { return rb_str_freeze(rb_usascii_str_new_cstr(s)); }
static rb_me_t *super_target(ectx *c, VALUE *sdc, rb13_frame_t **mfp);
static VALUE defined_of(rnode *e, ectx *c) {
    switch (e->type) {
    case N_NIL: return dstr("nil");
    case N_TRUE: return dstr("true");
    case N_FALSE: return dstr("false");
    case N_SELF: return dstr("self");
    case N_LVAR: return dstr("local-variable");
    case N_LASGN: case N_IASGN: case N_GASGN: case N_CVASGN: case N_CDECL: case N_MASGN: case N_OPASGN: case N_ATTRASGN:
        return dstr("assignment");
    case N_IVAR: return rb13_ivar_lookup(c->f->self, e->id, Qundef) != Qundef ? dstr("instance-variable") : Qnil;
    case N_GVAR: return rb13_gvar_defined(e->id) ? dstr("global-variable") : Qnil;
    case N_CVAR: return RTEST(rb_cvar_defined(cvar_base(c), e->id)) ? dstr("class variable") : Qnil;
    case N_CONST: return const_defined_lex(c->f->cref, e->id) ? dstr("constant") : Qnil;
    case N_COLON2: {
        if (!defined_of(e->a, c)) return Qnil;
        int ok;
        VALUE b = try_ev(e->a, c, &ok);
        if (!ok) return Qnil;
        if (!SPECIAL_CONST_P(b) && (BUILTIN_TYPE(b) == T_CLASS || BUILTIN_TYPE(b) == T_MODULE))
            return eval_const_defined(b, e->id) ? dstr("constant") : Qnil;
        return rb_respond_to(b, e->id) ? dstr("method") : Qnil;
    }
    case N_COLON3: return rb_const_defined(rb_cObject, e->id) ? dstr("constant") : Qnil;
    case N_NTH_REF: {
        VALUE m = rb_backref_get();
        if (NIL_P(m)) return Qnil;
        return NIL_P(rb_reg_nth_match((int)e->n, m)) ? Qnil : dstr("global-variable");
    }
    case N_BACK_REF: return NIL_P(rb_backref_get()) ? Qnil : dstr("global-variable");
    case N_YIELD: return c->f->blk ? dstr("yield") : Qnil;
    case N_SUPER: case N_ZSUPER: {
        VALUE sdc;
        rb13_frame_t *mf;
        return super_target(c, &sdc, &mf) ? dstr("super") : Qnil;
    }
    case N_CALL: {
        if (e->a) {
            if (NIL_P(defined_of(e->a, c))) return Qnil;
            int ok;
            VALUE r = try_ev(e->a, c, &ok);
            if (!ok) return Qnil;
            rb_me_t *me = rb13_method_entry(rb13_class_of(r), e->id, NULL);
            if (!me) return rb_obj_respond_to(r, e->id, 0) ? dstr("method") : Qnil;
            if (me->vis == VIS_PRIVATE) return Qnil;
            if (me->vis == VIS_PROTECTED && !RTEST(rb_obj_is_kind_of(c->f->self, me->owner))) return Qnil;
            return dstr("method");
        }
        for (rnode *a = e->b; a; a = a->next) if (NIL_P(defined_of(a->type == N_SPLAT ? a->a : a, c))) return Qnil;
        return rb13_method_entry(rb13_class_of(c->f->self), e->id, NULL) || rb_obj_respond_to(c->f->self, e->id, 1)
                   ? dstr("method") : Qnil;
    }
    case N_AND: case N_OR: case N_NOT: return dstr("expression");
    case N_SEQ: return e->a ? defined_of(e->a, c) : dstr("nil");
    default: return dstr("expression");
    }
}

/* ------------------------------------------------------------------ super */
static rb_me_t *super_target(ectx *c, VALUE *sdc, rb13_frame_t **mfp) {
    rb13_frame_t *mf = method_frame(c);
    *mfp = mf;
    if (!mf || !mf->me) return NULL;
    return rb13_super_entry(rb13_class_of(c->f->self), mf->klass, mf->me->orig_name, sdc);
}
static void zsuper_args(rb13_frame_t *mf, argbuf *ab) {
    ab_init(ab);
    rb_me_t *me = mf->me;
    if (me->type != ME_ISEQ)
        rb_raise(rb_eRuntimeError, "implicit argument passing of super from method defined by define_method() is not supported. Specify all arguments explicitly.");
    rargs *ra = (rargs *)me->def->a->x;
    if (!ra) return;
    VALUE *vars = (VALUE *)RIMEMO(mf->env)->a;
    int pos = 0;
    for (int i = 0; i < ra->npre; i++, pos++) ab_push(ab, ra->pre[i].masgn ? (pos < mf->argc ? mf->argv[pos] : Qnil) : vars[ra->pre[i].idx]);
    for (int i = 0; i < ra->nopt; i++) ab_push(ab, vars[ra->opt[i].idx]);
    if (ra->rest >= 0) {
        VALUE r = vars[ra->rest];
        if (!NIL_P(r)) for (long i = 0; i < RARRAY_LEN(r); i++) ab_push(ab, RARRAY_AREF(r, i));
    }
    for (int i = 0; i < ra->npost; i++) ab_push(ab, ra->post[i].masgn ? Qnil : vars[ra->post[i].idx]);
    if (ra->nkw > 0 || ra->kwrest >= 0) {
        VALUE h = rb_hash_new();
        for (int i = 0; i < ra->nkw; i++) rb_hash_aset(h, rb_id2sym(ra->kw[i].name), vars[ra->kw[i].idx]);
        if (ra->kwrest >= 0 && !NIL_P(vars[ra->kwrest])) rb_hash_foreach(vars[ra->kwrest], hash_merge_i, h);
        if (rb_hash_size_num(h) > 0) ab_push(ab, h);
    }
}
static VALUE ev_super(rnode *n, ectx *c) {
    VALUE sdc = 0;
    rb13_frame_t *mf;
    rb_me_t *sme = super_target(c, &sdc, &mf);
    if (!mf || !mf->me) rb_raise(rb_eRuntimeError, "super called outside of method");
    argbuf ab;
    if (n->type == N_ZSUPER) zsuper_args(mf, &ab);
    else build_args(n->b, c, &ab);
    ID mid = mf->me->orig_name;
    VALUE self = c->f->self;
    if (!sme) {
        VALUE a[2] = {rb_sprintf("super: no superclass method `%s' for %s", rb_id2name(mid), RSTRING_PTR(rb_inspect(self))),
                      rb_id2sym(mid)};
        rb_exc_raise(rb_class_new_instance(2, a, rb_eNoMethodError));
    }
    callinfo ci = {self, mid, ab.n, ab.p, CALL_FCALL, sme, sdc};
    if (n->c) return invoke_literal_block(&ci, n->c, c);
    rb13_block_t *blk = ab.bp;
    int has_pass = 0;
    for (rnode *x = n->b; x; x = x->next) if (x->type == N_BLOCK_PASS) has_pass = 1;
    if (!has_pass) blk = mf->blk;
    return invoke(&ci, blk);
}

/* ------------------------------------------------------------------ definições */
static int def_visibility(ectx *c, VALUE klass) {
    rb13_frame_t *f = c->f;
    while (f && (f->flags & (FR_CFUNC))) f = f->prev;
    if (!f) return VIS_PUBLIC;
    if (f->flags & FR_CLASS) return f->visi;
    if (f->flags & FR_TOP) return klass == rb_cObject ? (f->visi == VIS_PUBLIC ? VIS_PRIVATE : f->visi) : VIS_PUBLIC;
    return VIS_PUBLIC;
}
static VALUE ev_def(rnode *n, ectx *c) {
    VALUE cref = c->f->cref ? c->f->cref : top_cref;
    VALUE klass;
    int vis;
    if (n->type == N_DEFS) {
        VALUE obj = ev(n->b, c);
        klass = rb_singleton_class(obj);
        vis = VIS_PUBLIC;
    } else {
        klass = rb13_cref_klass(cref);
        vis = def_visibility(c, klass);
    }
    rb_me_t *me = rb13_add_method(klass, n->id, ME_ISEQ, vis == VIS_MODFUNC ? VIS_PRIVATE : vis);
    me->def = n;
    me->proc = cref;
    rb_gc_register_mark_object(cref);
    if (vis == VIS_MODFUNC) {
        rb_me_t *sm = rb13_add_method(rb_singleton_class(klass), n->id, ME_ISEQ, VIS_PUBLIC);
        sm->def = n;
        sm->proc = cref;
    }
    VALUE sym = rb_id2sym(n->id);
    if (RBASIC(klass)->flags & FL_SINGLETON) {
        VALUE att = rb13_singleton_attached(klass);
        rb_funcall(att, rb13_id_singleton_method_added, 1, sym);
    } else {
        rb_funcall(klass, rb13_id_method_added, 1, sym);
        if (vis == VIS_MODFUNC) rb_funcall(klass, rb13_id_singleton_method_added, 1, sym);
    }
    return sym;
}
static VALUE exec_class_body(VALUE klass, rnode *sc, ectx *c) {
    rb13_frame_t f;
    rb13_push_frame(&f, klass, 0, FR_CLASS);
    f.cref = rb13_cref_new(klass, c->f->cref ? c->f->cref : top_cref);
    f.env = env_new3(sc->n, 0, sc->v);
    f.file = sc->file;
    f.line = sc->line;
    f.visi = VIS_PUBLIC;
    ectx cc;
    memset(&cc, 0, sizeof cc);
    cc.f = &f;
    cc.loop_tag = cc.next_tag = cc.break_tag = cc.ret_tag = cc.retry_tag = Qnil;
    if (rb13_event_mask & 0x02) rb13_exec_event_hooks(0x02, klass, 0, 0, Qnil);
    VALUE r = sc->a ? ev(sc->a, &cc) : Qnil;
    if (rb13_event_mask & 0x04) rb13_exec_event_hooks(0x04, klass, 0, 0, Qnil);
    rb13_pop_frame(&f);
    return r;
}
static VALUE class_outer(rnode *cp, ectx *c) {
    if (cp->type == N_CONST) return rb13_cref_klass(c->f->cref);
    if (cp->type == N_COLON3) return rb_cObject;
    VALUE o = ev(cp->a, c);
    if (SPECIAL_CONST_P(o) || (BUILTIN_TYPE(o) != T_CLASS && BUILTIN_TYPE(o) != T_MODULE))
        rb_raise(rb_eTypeError, "%s is not a class/module", RSTRING_PTR(rb_inspect(o)));
    return o;
}
static VALUE ev_class(rnode *n, ectx *c) {
    VALUE outer = class_outer(n->a, c);
    ID id = n->a->id;
    VALUE super = n->b ? ev(n->b, c) : 0;
    if (super && (SPECIAL_CONST_P(super) || BUILTIN_TYPE(super) != T_CLASS))
        rb_raise(rb_eTypeError, "superclass must be a Class (%s given)", rb_obj_classname(super));
    int found;
    VALUE k = rb13_const_lookup(outer, id, 0, 0, &found);
    if (!found && n->a->type == N_CONST && outer != rb_cObject && 0) k = Qundef;
    if (found) {
        if (SPECIAL_CONST_P(k) || BUILTIN_TYPE(k) != T_CLASS)
            rb_raise(rb_eTypeError, "%s is not a class", rb_id2name(id));
        if (super && rb_class_superclass(k) != super)
            rb_raise(rb_eTypeError, "superclass mismatch for class %s", rb_id2name(id));
    } else k = rb_define_class_id_under(outer, id, super ? super : rb_cObject);
    return exec_class_body(k, n->c, c);
}
static VALUE ev_module(rnode *n, ectx *c) {
    VALUE outer = class_outer(n->a, c);
    ID id = n->a->id;
    int found;
    VALUE m = rb13_const_lookup(outer, id, 0, 0, &found);
    if (found) {
        if (SPECIAL_CONST_P(m) || BUILTIN_TYPE(m) != T_MODULE) rb_raise(rb_eTypeError, "%s is not a module", rb_id2name(id));
    } else m = rb_define_module_id_under(outer, id);
    return exec_class_body(m, n->c, c);
}

/* ------------------------------------------------------------------ laços */
static VALUE ev_while(rnode *n, ectx *c) {
    ectx lc = *c;
    lc.loop_tag = rb13_new_tag_id();
    volatile VALUE lt = lc.loop_tag;
    volatile int first = (n->n & 2) != 0;
    volatile int redo = 0;
    volatile VALUE result = Qnil;
    int until = n->n & 1;
    rb13_tag_t tag;
    RB13_PUSH_TAG(tag);
    int st;
    for (;;) {
        st = RB13_EXEC_TAG(tag);
        if (st == 0) {
            for (;;) {
                if (!first && !redo) {
                    VALUE cv = ev(n->a, &lc);
                    if (until ? RTEST(cv) : !RTEST(cv)) break;
                }
                first = 0;
                redo = 0;
                rb13_check_ints();
                if (n->b) ev(n->b, &lc);
            }
            break;
        }
        if (tag.target == lt && st == TAG_NEXT) { rb13_th->cfp = tag.frame; tag.state = 0; continue; }
        if (tag.target == lt && st == TAG_REDO) { rb13_th->cfp = tag.frame; tag.state = 0; redo = 1; continue; }
        if (tag.target == lt && st == TAG_BREAK) { result = tag.val; st = 0; break; }
        break;
    }
    RB13_POP_TAG(tag);
    if (st) rb13_jump(st, tag.val, tag.target);
    return result;
}
static VALUE ev_for(rnode *n, ectx *c) {
    VALUE recv = ev(n->b, c);
    callinfo ci = {recv, rb13_id_each, 0, NULL, CALL_PUBLIC, NULL, 0};
    return invoke_literal_block(&ci, n->c, c);
}

/* ------------------------------------------------------------------ begin/rescue/ensure */
static int rescue_match(rnode *r, VALUE exc, ectx *c) {
    if (!r->a) return RTEST(rb_obj_is_kind_of(exc, rb_eStandardError));
    for (rnode *x = r->a; x; x = x->next) {
        VALUE list;
        if (x->type == N_SPLAT) list = splat_value(ev(x->a, c));
        else { VALUE v = ev(x, c); list = rb_ary_new_from_values(1, &v); }
        for (long i = 0; i < RARRAY_LEN(list); i++) {
            VALUE k = RARRAY_AREF(list, i);
            if (SPECIAL_CONST_P(k) || (BUILTIN_TYPE(k) != T_CLASS && BUILTIN_TYPE(k) != T_MODULE))
                rb_raise(rb_eTypeError, "class or module required for rescue clause");
            if (RTEST(rb_funcall(k, rb13_id_eqq, 1, exc))) return 1;
        }
    }
    return 0;
}
static VALUE ev_rescue(rnode *n, ectx *c) {
    if (!n->b) {
        VALUE r = n->a ? ev(n->a, c) : Qnil;
        if (n->c) r = ev(n->c, c);
        return r;
    }
    VALUE old_err = rb13_th->errinfo;
    ectx rc = *c;
    rc.retry_tag = rb13_new_tag_id();
    volatile VALUE rt = rc.retry_tag;
    for (;;) {
        rb13_tag_t tag;
        volatile VALUE r = Qnil;
        RB13_PUSH_TAG(tag);
        int st = RB13_EXEC_TAG(tag);
        if (st == 0) r = n->a ? ev(n->a, c) : Qnil;
        RB13_POP_TAG(tag);
        if (st == 0) {
            if (n->c) r = ev(n->c, c);
            return r;
        }
        if (st != TAG_RAISE) rb13_jump(st, tag.val, tag.target);
        VALUE exc = rb13_th->errinfo;
        rnode *hit = NULL;
        for (rnode *x = n->b; x && !hit; x = x->next) if (rescue_match(x, exc, c)) hit = x;
        if (!hit) rb13_jump(TAG_RAISE, exc, Qnil);
        if (hit->b) assign(hit->b, exc, c);
        rb13_tag_t t2;
        volatile VALUE hr = Qnil;
        RB13_PUSH_TAG(t2);
        int st2 = RB13_EXEC_TAG(t2);
        if (st2 == 0) hr = hit->c ? ev(hit->c, &rc) : Qnil;
        RB13_POP_TAG(t2);
        if (st2 == TAG_RETRY && t2.target == rt) { rb13_th->errinfo = old_err; continue; }
        if (st2) rb13_jump(st2, t2.val, t2.target);
        rb13_th->errinfo = old_err;
        return hr;
    }
}
static VALUE ev_begin(rnode *n, ectx *c) {
    if (!n->d) return ev_rescue(n, c);
    rb13_tag_t tag;
    volatile VALUE r = Qnil;
    RB13_PUSH_TAG(tag);
    int st = RB13_EXEC_TAG(tag);
    if (st == 0) r = ev_rescue(n, c);
    RB13_POP_TAG(tag);
    VALUE err = rb13_th->errinfo;
    ev(n->d, c);
    if (st) {
        if (st == TAG_RAISE) rb13_th->errinfo = err;
        rb13_jump(st, tag.val, tag.target);
    }
    return r;
}

/* ------------------------------------------------------------------ atribuição composta */
static VALUE opasgn_value(rnode *n, VALUE cur, ectx *c, int *skip) {
    *skip = 0;
    if (n->n == 1) { if (RTEST(cur)) { *skip = 1; return cur; } return ev(n->b, c); }
    if (n->n == 2) { if (!RTEST(cur)) { *skip = 1; return cur; } return ev(n->b, c); }
    VALUE arg = ev(n->b, c);
    return rb13_call(cur, n->id, 1, &arg, NULL, CALL_PUBLIC);
}
static VALUE ev_opasgn(rnode *n, ectx *c) {
    rnode *l = n->a;
    int skip;
    if (l->type == N_ATTRASGN) {
        VALUE recv = ev(l->a, c);
        if ((l->n & CF_SAFE) && NIL_P(recv)) return Qnil;
        argbuf ab;
        build_args(l->b, c, &ab);
        const char *sn = rb_id2name(l->id);
        ID getter = rb_intern2(sn, (long)strlen(sn) - 1);
        int scope = (l->n & CF_SELF) ? CALL_FCALL : CALL_PUBLIC;
        VALUE cur = rb13_call(recv, getter, ab.n, ab.p, NULL, scope);
        VALUE v = opasgn_value(n, cur, c, &skip);
        if (skip) return v;
        ab_push(&ab, v);
        rb13_call(recv, l->id, ab.n, ab.p, NULL, scope);
        return v;
    }
    VALUE cur;
    switch (l->type) {
    case N_LASGN: cur = *lvar_slot(c, l); break;
    case N_IASGN: cur = rb13_ivar_lookup(c->f->self, l->id, Qnil); break;
    case N_GASGN: cur = rb13_gvar_get(l->id); break;
    case N_CVASGN:
        cur = (n->n == 1 && !RTEST(rb_cvar_defined(cvar_base(c), l->id))) ? Qnil : rb_cvar_get(cvar_base(c), l->id);
        break;
    case N_CDECL: {
        VALUE base = cdecl_base(l, c);
        if (n->n == 1 && !eval_const_defined(base, l->id)) cur = Qnil;
        else cur = l->b ? rb_const_get_from(base, l->id) : rb13_const_lex(c->f->cref, l->id);
        VALUE v = opasgn_value(n, cur, c, &skip);
        if (!skip) rb_const_set(base, l->id, v);
        return v;
    }
    default: rb_raise(rb_eSyntaxError, "unexpected operator-assignment");
    }
    VALUE v = opasgn_value(n, cur, c, &skip);
    if (!skip) assign(l, v, c);
    return v;
}

/* ------------------------------------------------------------------ saltos */
static VALUE jump_value(rnode *n, ectx *c) { return n->a ? ev(n->a, c) : Qnil; }
static void ev_break(rnode *n, ectx *c) __attribute__((noreturn));
static void ev_break(rnode *n, ectx *c) {
    VALUE v = jump_value(n, c);
    if (!NIL_P(c->loop_tag)) rb13_jump(TAG_BREAK, v, c->loop_tag);
    if (c->lambda) rb13_jump(TAG_BREAK, v, c->break_tag);
    if (NIL_P(c->break_tag) || !break_target_active(c->break_tag)) localjump("break from proc-closure", v, "break");
    rb13_jump(TAG_BREAK, v, c->break_tag);
}
static void ev_next(rnode *n, ectx *c) __attribute__((noreturn));
static void ev_next(rnode *n, ectx *c) {
    VALUE v = jump_value(n, c);
    if (!NIL_P(c->loop_tag)) rb13_jump(TAG_NEXT, v, c->loop_tag);
    if (!NIL_P(c->next_tag)) rb13_jump(TAG_NEXT, v, c->next_tag);
    localjump("unexpected next", v, "next");
}
static void ev_return(rnode *n, ectx *c) __attribute__((noreturn));
static void ev_return(rnode *n, ectx *c) {
    VALUE v = jump_value(n, c);
    if (NIL_P(c->ret_tag) || !c->ret_tag || !frame_active(c->ret_tag)) localjump("unexpected return", v, "return");
    rb13_jump(TAG_RETURN, v, c->ret_tag);
}

/* ------------------------------------------------------------------ chamada */
static VALUE ev_call(rnode *n, ectx *c) {
    VALUE recv;
    int scope;
    if (n->a) {
        recv = ev(n->a, c);
        if ((n->n & CF_SAFE) && NIL_P(recv)) return Qnil;
        scope = CALL_PUBLIC;
    } else {
        recv = c->f->self;
        scope = (n->n & CF_VCALL) ? CALL_VCALL : CALL_FCALL;
    }
    argbuf ab;
    if (n->b) build_args(n->b, c, &ab);
    else ab_init(&ab);
    if (n->c) {
        callinfo ci = {recv, n->id, ab.n, ab.p, scope, NULL, 0};
        return invoke_literal_block(&ci, n->c, c);
    }
    return rb13_call(recv, n->id, ab.n, ab.p, ab.bp, scope);
}
static VALUE ev_yield(rnode *n, ectx *c) {
    rb13_block_t *b = c->f->blk;
    if (!b) localjump("no block given (yield)", Qnil, "noreason");
    argbuf ab;
    if (n->b) build_args(n->b, c, &ab);
    else ab_init(&ab);
    return rb13_yield_blk(b, ab.n, ab.p, Qnil, Qnil, 0);
}
static VALUE ev_lambda(rnode *n, ectx *c) {
    rb13_block_t b;
    make_block(&b, n->a, c);
    b.lambda = 1;
    return rb13_proc_new_from_block(&b, 1);
}
static VALUE ev_match2(rnode *n, ectx *c) {
    VALUE re = ev(n->a, c), s = ev(n->b, c);
    VALUE r = rb_funcall(re, rb_intern("=~"), 1, s);
    VALUE m = rb_backref_get();
    for (rnode *x = n->c; x; x = x->next) {
        VALUE v = NIL_P(m) ? Qnil : rb_funcall(m, id_aref, 1, x->v);
        *lvar_slot(c, x) = v;
    }
    return r;
}

/* ------------------------------------------------------------------ fim do programa (END/at_exit) */
typedef struct endproc { void (*func)(VALUE); VALUE data; struct endproc *next; } endproc;
static endproc *end_procs;
static VALUE end_procs_keep;
void rb_set_end_proc(void (*func)(VALUE), VALUE data) {
    endproc *e = malloc(sizeof *e);
    e->func = func;
    e->data = data;
    e->next = end_procs;
    end_procs = e;
    if (!end_procs_keep) { end_procs_keep = rb_ary_new(); rb_gc_register_mark_object(end_procs_keep); }
    rb_ary_push(end_procs_keep, data);
}
static void call_end_proc(VALUE proc) { rb_proc_call(proc, rb_ary_new()); }
static VALUE run_end_i(VALUE a) {
    endproc *e = (endproc *)a;
    e->func(e->data);
    return Qnil;
}
void rb_exec_end_proc(void) {
    while (end_procs) {
        endproc *e = end_procs;
        end_procs = e->next;
        int st = 0;
        rb_protect(run_end_i, (VALUE)e, &st);
        if (st == TAG_RAISE) {
            VALUE err = rb13_th->errinfo;
            if (!RTEST(rb_obj_is_kind_of(err, rb_eSystemExit))) rb13_error_print(err);
            rb13_th->errinfo = Qnil;
        }
        free(e);
    }
}
static VALUE f_at_exit(VALUE self) {
    (void)self;
    if (!rb_block_given_p()) rb_raise(rb_eArgError, "called without a block");
    VALUE p = rb_block_proc();
    rb_set_end_proc(call_end_proc, p);
    return p;
}

/* ------------------------------------------------------------------ o avaliador */
static VALUE ev(rnode *n, ectx *c) {
    if (!n) return Qnil;
again:
    c->f->line = n->line;
    switch (n->type) {
    case N_NIL: return Qnil;
    case N_TRUE: return Qtrue;
    case N_FALSE: return Qfalse;
    case N_SELF: return c->f->self;
    case N_LIT: return n->v;
    case N_STR: return n->n ? n->v : rb_str_dup(n->v);
    case N_DSTR: return ev_dstr(n->a, c);
    case N_XSTR: {
        VALUE s = rb_str_dup(n->v);
        return rb13_call(c->f->self, id_backquote, 1, &s, NULL, CALL_FCALL);
    }
    case N_DXSTR: {
        VALUE s = ev_dstr(n->a, c);
        return rb13_call(c->f->self, id_backquote, 1, &s, NULL, CALL_FCALL);
    }
    case N_DSYM: return rb_str_intern(ev_dstr(n->a, c));
    case N_REGEX: return n->v;
    case N_DREGEX: {
        if (n->m && n->v != Qnil) return n->v;
        VALUE src = rb_str_new(0, 0);
        for (rnode *x = n->a; x; x = x->next) {
            if (x->type == N_STR) { rb_str_append(src, x->v); continue; }
            VALUE v = x->type == N_SEQ ? (x->a ? ev(x->a, c) : Qnil) : ev(x, c);
            if (!STRING_P(v)) v = rb_obj_as_string(v);
            rb_str_append(src, v);
        }
        VALUE re = rb_reg_new_str(src, (int)n->n);
        if (n->m) { n->v = re; rb_gc_register_mark_object(re); }
        return re;
    }
    case N_ARRAY: return ev_array(n->a, c);
    case N_HASH: return ev_hash(n, c);
    case N_LVAR: return *lvar_slot(c, n);
    case N_LASGN: { VALUE v = ev(n->a, c); *lvar_slot(c, n) = v; return v; }
    case N_IVAR: return rb13_ivar_lookup(c->f->self, n->id, Qnil);
    case N_IASGN: { VALUE v = ev(n->a, c); rb_ivar_set(c->f->self, n->id, v); return v; }
    case N_GVAR: return rb13_gvar_get(n->id);
    case N_GASGN: { VALUE v = ev(n->a, c); rb13_gvar_set(n->id, v); return v; }
    case N_CVAR: return rb_cvar_get(cvar_base(c), n->id);
    case N_CVASGN: { VALUE v = ev(n->a, c); rb_cvar_set(cvar_base(c), n->id, v); return v; }
    case N_CONST: return rb13_const_lex(c->f->cref ? c->f->cref : top_cref, n->id);
    case N_COLON2: {
        VALUE b = ev(n->a, c);
        if (SPECIAL_CONST_P(b) || (BUILTIN_TYPE(b) != T_CLASS && BUILTIN_TYPE(b) != T_MODULE))
            rb_raise(rb_eTypeError, "%s is not a class/module", RSTRING_PTR(rb_inspect(b)));
        return rb_const_get_from(b, n->id);
    }
    case N_COLON3: return rb_const_get(rb_cObject, n->id);
    case N_CDECL: { VALUE v = ev(n->a, c); rb_const_set(cdecl_base(n, c), n->id, v); return v; }
    case N_NTH_REF: return rb_reg_nth_match((int)n->n, rb_backref_get());
    case N_BACK_REF: {
        VALUE m = rb_backref_get();
        if (NIL_P(m)) return Qnil;
        switch (n->n) {
        case '&': return rb_reg_last_match(m);
        case '`': return rb_reg_match_pre(m);
        case '\'': return rb_reg_match_post(m);
        default: return rb_reg_match_last(m);
        }
    }
    case N_CALL: return ev_call(n, c);
    case N_ATTRASGN: { VALUE v = ev(n->c, c); return attrasgn(n, v, c); }
    case N_SUPER: case N_ZSUPER: return ev_super(n, c);
    case N_YIELD: return ev_yield(n, c);
    case N_AND: { VALUE v = ev(n->a, c); if (!RTEST(v)) return v; n = n->b; goto again; }
    case N_OR: { VALUE v = ev(n->a, c); if (RTEST(v)) return v; n = n->b; goto again; }
    case N_NOT: { VALUE v = ev(n->a, c); return rb13_call(v, rb13_id_not, 0, NULL, NULL, CALL_PUBLIC); }
    case N_IF: {
        VALUE v = ev(n->a, c);
        n = RTEST(v) ? n->b : n->c;
        if (!n) return Qnil;
        goto again;
    }
    case N_WHILE: return ev_while(n, c);
    case N_FOR: return ev_for(n, c);
    case N_CASE: {
        VALUE subj = n->a ? ev(n->a, c) : Qundef;
        for (rnode *w = n->b; w; w = w->next) {
            for (rnode *x = w->a; x; x = x->next) {
                if (x->type == N_SPLAT) {
                    VALUE list = splat_value(ev(x->a, c));
                    for (long i = 0; i < RARRAY_LEN(list); i++) {
                        VALUE k = RARRAY_AREF(list, i);
                        if (subj == Qundef ? RTEST(k) : RTEST(rb_funcall(k, rb13_id_eqq, 1, subj))) { n = w->b; goto when_hit; }
                    }
                    continue;
                }
                VALUE k = ev(x, c);
                if (subj == Qundef ? RTEST(k) : RTEST(rb_funcall(k, rb13_id_eqq, 1, subj))) { n = w->b; goto when_hit; }
            }
        }
        n = n->c;
    when_hit:
        if (!n) return Qnil;
        goto again;
    }
    case N_BREAK: ev_break(n, c);
    case N_NEXT: ev_next(n, c);
    case N_REDO:
        if (!NIL_P(c->loop_tag)) rb13_jump(TAG_REDO, Qnil, c->loop_tag);
        rb13_jump(TAG_REDO, Qnil, c->next_tag);
    case N_RETRY:
        if (NIL_P(c->retry_tag)) rb_raise(rb_eSyntaxError, "Invalid retry");
        rb13_jump(TAG_RETRY, Qnil, c->retry_tag);
    case N_RETURN: ev_return(n, c);
    case N_BEGIN: return ev_begin(n, c);
    case N_DEF: case N_DEFS: return ev_def(n, c);
    case N_CLASS: return ev_class(n, c);
    case N_MODULE: return ev_module(n, c);
    case N_SCLASS: return exec_class_body(rb_singleton_class(ev(n->a, c)), n->c, c);
    case N_MASGN: {
        VALUE v;
        if (n->d->type == N_ARRAY) v = ev_array(n->d->a, c);
        else v = ev(n->d, c);
        masgn(n, v, c);
        return v;
    }
    case N_OPASGN: return ev_opasgn(n, c);
    case N_DOT2: case N_DOT3: {
        VALUE a = ev(n->a, c);
        VALUE b = n->b ? ev(n->b, c) : Qnil;
        return rb_range_new(a, b, n->type == N_DOT3);
    }
    case N_DEFINED: return defined_of(n->a, c);
    case N_ALIAS: rb_alias(rb13_cref_klass(c->f->cref), n->id, (ID)n->m); return Qnil;
    case N_VALIAS: rb_alias_variable(n->id, (ID)n->m); return Qnil;
    case N_UNDEF:
        for (rnode *x = n->b; x; x = x->next) rb_undef(rb13_cref_klass(c->f->cref), rb_sym2id(x->v));
        return Qnil;
    case N_LAMBDA: return ev_lambda(n, c);
    case N_SPLAT: return splat_value(ev(n->a, c));
    case N_MATCH2: return ev_match2(n, c);
    case N_SEQ: {
        rnode *x = n->a;
        if (!x) return Qnil;
        for (; x->next; x = x->next) {
            if (rb13_event_mask & 0x01) { c->f->line = x->line; rb13_exec_event_hooks(0x01, c->f->self, 0, 0, Qnil); }
            ev(x, c);
        }
        if (rb13_event_mask & 0x01) { c->f->line = x->line; rb13_exec_event_hooks(0x01, c->f->self, 0, 0, Qnil); }
        n = x;
        goto again;
    }
    case N_SCOPE: n = n->a; if (!n) return Qnil; goto again;
    case N_POSTEXE: {
        if (n->m) return Qnil;
        n->m = 1;
        rb13_block_t b;
        make_block(&b, n->a, c);
        VALUE p = rb13_proc_new_from_block(&b, 0);
        rb_set_end_proc(call_end_proc, p);
        return Qnil;
    }
    case N_ENCODING: return rb_enc_from_encoding(rb_utf8_encoding());
    case N_ITER: return Qnil;
    case N_BLOCK_PASS: return ev(n->a, c);
    case N_DSPLAT: return ev(n->a, c);
    }
    rb_raise(rb_eNotImpError, "node type %d not supported by the evaluator", n->type);
}

/* ------------------------------------------------------------------ entrada: avaliar uma árvore */
VALUE rb13_eval_node(struct rnode *n, VALUE self, VALUE cref, VALUE env) {
    rb13_frame_t *caller = rb13_th->cfp;
    rb13_frame_t f;
    rb13_push_frame(&f, self, caller ? caller->mid : 0, FR_EVAL);
    f.cref = cref && !NIL_P(cref) ? cref : top_cref;
    rnode *sc = n;
    f.env = sc->type == N_SCOPE ? env_new3(sc->n, NIL_P(env) ? 0 : env, sc->v) : (NIL_P(env) || !env ? env_new3(0, 0, Qnil) : env);
    f.file = n->file;
    f.line = n->line;
    f.blk = caller ? caller->blk : NULL;
    ectx c;
    memset(&c, 0, sizeof c);
    c.f = &f;
    c.loop_tag = c.next_tag = c.break_tag = c.ret_tag = c.retry_tag = Qnil;
    VALUE r = ev(sc->type == N_SCOPE ? sc->a : sc, &c);
    rb13_pop_frame(&f);
    return r;
}
/* executa um programa inteiro no topo (script, require, load) */
static VALUE run_toplevel(rnode *sc, VALUE self, VALUE cref) {
    rb13_frame_t f;
    rb13_push_frame(&f, self, 0, FR_TOP);
    f.cref = cref;
    f.env = env_new3(sc->n, 0, sc->v);
    f.file = sc->file;
    f.line = sc->line;
    f.visi = VIS_PRIVATE;
    f.blk = NULL;
    ectx c;
    memset(&c, 0, sizeof c);
    c.f = &f;
    c.loop_tag = c.next_tag = c.break_tag = c.retry_tag = Qnil;
    c.ret_tag = f.tag;
    rb13_tag_t tag;
    volatile VALUE r = Qnil;
    RB13_PUSH_TAG(tag);
    int st = RB13_EXEC_TAG(tag);
    if (st == 0) r = ev(sc->a, &c);
    else if (st == TAG_RETURN && tag.target == f.tag) { r = Qnil; st = 0; }
    RB13_POP_TAG(tag);
    if (st) rb13_jump(st, tag.val, tag.target);
    rb13_pop_frame(&f);
    return r;
}
static rnode *parse_or_raise(VALUE src, const char *file, int line, VALUE env) {
    VALUE err = Qnil;
    src = rb13_str_cstr(src);
    rnode *sc = rb13_parse_scoped(RSTRING_PTR(src), RSTRING_LEN(src), file, line, NIL_P(env) || !env ? Qnil : rb13_env_names_chain(env), &err);
    if (!sc) rb_exc_raise(err);
    return sc;
}
/* eval de string no contexto dado; *out_env recebe o ambiente novo (Binding) */
static VALUE eval_string_full(VALUE src, VALUE self, VALUE cref, VALUE env, rb13_frame_t *caller, const char *file, int line,
                              int flags, VALUE *out_env) {
    rnode *sc = parse_or_raise(src, file, line, env);
    rb13_frame_t f;
    rb13_push_frame(&f, self, caller ? caller->mid : 0, FR_EVAL | flags);
    f.cref = cref && !NIL_P(cref) ? cref : top_cref;
    f.env = env_new3(sc->n, NIL_P(env) ? 0 : env, sc->v);
    f.file = sc->file;
    f.line = line;
    f.blk = caller ? caller->blk : NULL;
    f.me = caller ? caller->me : NULL;
    f.klass = caller ? caller->klass : 0;
    f.visi = caller ? caller->visi : VIS_PUBLIC;
    if (caller && !(flags & FR_CLASS)) f.flags |= caller->flags & (FR_TOP | FR_CLASS);
    ectx c;
    memset(&c, 0, sizeof c);
    c.f = &f;
    c.loop_tag = c.next_tag = c.break_tag = c.retry_tag = Qnil;
    c.ret_tag = caller && (caller->flags & FR_METHOD) ? caller->tag : Qnil;
    c.mframe = caller && caller->me ? caller : NULL;
    if (out_env) *out_env = f.env;
    VALUE r = ev(sc->a, &c);
    rb13_pop_frame(&f);
    return r;
}
static rb13_frame_t *ruby_caller(void) {
    rb13_frame_t *f = rb13_th->cfp;
    while (f && (f->flags & FR_CFUNC)) f = f->prev;
    return f;
}
VALUE rb13_eval_str_in(VALUE src, VALUE self, VALUE cref_klass, const char *file, int line, VALUE binding_env, int under) {
    rb13_frame_t *caller = ruby_caller();
    VALUE base = caller && caller->cref ? caller->cref : top_cref;
    VALUE cref = under && cref_klass ? rb13_cref_new(cref_klass, base) : base;
    return eval_string_full(src, self, cref, binding_env, caller, file ? file : "(eval)", line > 0 ? line : 1,
                            under ? FR_CLASS : 0, NULL);
}
VALUE rb_eval_string(const char *s) {
    VALUE src = rb_str_new_cstr(s);
    rnode *sc = parse_or_raise(src, "(eval)", 1, Qnil);
    return run_toplevel(sc, rb13_top_self, top_cref);
}
static VALUE eval_string_i(VALUE s) { return rb_eval_string((const char *)s); }
VALUE rb_eval_string_protect(const char *s, int *state) { return rb_protect(eval_string_i, (VALUE)s, state); }
typedef struct { const char *s; VALUE self, cref; } wraparg;
static VALUE eval_wrap_i(VALUE a) {
    wraparg *w = (wraparg *)a;
    rnode *sc = parse_or_raise(rb_str_new_cstr(w->s), "(eval)", 1, Qnil);
    return run_toplevel(sc, w->self, w->cref);
}
VALUE rb_eval_string_wrap(const char *s, int *state) {
    VALUE mod = rb_module_new();
    VALUE self = rb_obj_clone(rb13_top_self);
    rb_extend_object(self, mod);
    wraparg w = {s, self, rb13_cref_new(mod, top_cref)};
    int st = 0;
    VALUE r = rb_protect(eval_wrap_i, (VALUE)&w, &st);
    if (state) *state = st;
    return r;
}

/* ------------------------------------------------------------------ Binding */
typedef struct { VALUE self, env, cref, file; int line; rb13_frame_t *frame; VALUE frame_tag; } rb13_binding_t;
static void binding_mark(void *p) {
    rb13_binding_t *b = p;
    rb_gc_mark(b->self); rb_gc_mark(b->env); rb_gc_mark(b->cref); rb_gc_mark(b->file);
}
static size_t binding_size(const void *p) { (void)p; return sizeof(rb13_binding_t); }
static const rb_data_type_t binding_type = {"binding", {binding_mark, RUBY_DEFAULT_FREE, binding_size, {0, 0}}, NULL, NULL, 0};
static VALUE binding_alloc(VALUE self, VALUE env, VALUE cref, const char *file, int line, rb13_frame_t *fr) {
    rb13_binding_t *b = ruby_xcalloc(1, sizeof *b);
    b->self = self;
    b->env = env ? env : env_new3(0, 0, rb_ary_new());
    b->cref = cref ? cref : top_cref;
    b->file = rb_str_new_cstr(file ? file : "(eval)");
    b->line = line;
    b->frame = fr;
    b->frame_tag = fr ? fr->tag : Qnil;
    return rb_data_typed_object_wrap(rb_cBinding, b, &binding_type);
}
static rb13_binding_t *get_binding(VALUE v) { return rb_check_typeddata(v, &binding_type); }
VALUE rb13_binding_new(void) {
    rb13_frame_t *f = ruby_caller();
    if (!f) return binding_alloc(rb13_top_self, 0, top_cref, rb13_cur_file(), rb13_cur_line(), NULL);
    return binding_alloc(f->self, f->env, f->cref, f->file, f->line, f);
}
VALUE rb_binding_new(void) { return rb13_binding_new(); }
/* binding de um frame qualquer (TracePoint#binding, depurador): o primeiro frame Ruby a partir de f */
VALUE rb13_binding_for_frame(rb13_frame_t *f) {
    while (f && (f->flags & FR_CFUNC)) f = f->prev;
    if (!f) return Qnil;
    return binding_alloc(f->self, f->env, f->cref, f->file, f->line, f);
}
static VALUE f_binding(VALUE self) {
    (void)self;
    rb13_frame_t *f = rb13_th->cfp ? rb13_th->cfp->prev : NULL;
    while (f && (f->flags & FR_CFUNC)) f = f->prev;
    if (!f) return rb13_binding_new();
    return binding_alloc(f->self, f->env, f->cref, f->file, f->line, f);
}
static VALUE binding_eval(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 1, 3);
    rb13_binding_t *b = get_binding(self);
    VALUE src = argv[0];
    rb_string_value(&src);
    const char *file = argc > 1 ? RSTRING_PTR(rb13_str_cstr(rb_String(argv[1]))) : RSTRING_PTR(rb13_str_cstr(b->file));
    int line = argc > 2 ? NUM2INT(argv[2]) : (argc > 1 ? 1 : b->line);
    rb13_frame_t *fr = b->frame && frame_active(b->frame_tag) ? b->frame : NULL;
    VALUE out = 0;
    VALUE r = eval_string_full(src, b->self, b->cref, b->env, fr, file, line, 0, &out);
    if (out) b->env = out;
    return r;
}
static int env_find(VALUE env, ID id, VALUE **slot) {
    for (VALUE e = env; e && !NIL_P(e); e = RIMEMO(e)->c) {
        VALUE nm = RIMEMO(e)->d;
        if (!nm || NIL_P(nm)) continue;
        for (long i = 0; i < RARRAY_LEN(nm) && i < (long)RIMEMO(e)->b; i++)
            if (rb_sym2id(RARRAY_AREF(nm, i)) == id) { *slot = &((VALUE *)RIMEMO(e)->a)[i]; return 1; }
    }
    return 0;
}
static ID check_local_name(VALUE sym) {
    ID id = rb_to_id(sym);
    if (!rb_is_local_id(id)) rb_name_error(id, "wrong local variable name `%s' for %s", rb_id2name(id), "binding");
    return id;
}
static VALUE binding_lvar_get(VALUE self, VALUE sym) {
    ID id = check_local_name(sym);
    VALUE *slot;
    if (!env_find(get_binding(self)->env, id, &slot)) rb_name_error(id, "local variable `%s' is not defined for %s", rb_id2name(id), RSTRING_PTR(rb_inspect(self)));
    return *slot;
}
static VALUE binding_lvar_set(VALUE self, VALUE sym, VALUE v) {
    ID id = check_local_name(sym);
    rb13_binding_t *b = get_binding(self);
    VALUE *slot;
    if (env_find(b->env, id, &slot)) { *slot = v; return v; }
    VALUE names = rb_ary_new_from_values(1, (VALUE[]){rb_id2sym(id)});
    VALUE e = env_new3(1, b->env, names);
    ((VALUE *)RIMEMO(e)->a)[0] = v;
    b->env = e;
    return v;
}
static VALUE binding_lvar_defined(VALUE self, VALUE sym) {
    ID id = check_local_name(sym);
    VALUE *slot;
    return RB_BOOL(env_find(get_binding(self)->env, id, &slot));
}
static VALUE env_local_names(VALUE env) {
    VALUE a = rb_ary_new();
    for (VALUE e = env; e && !NIL_P(e); e = RIMEMO(e)->c) {
        VALUE nm = RIMEMO(e)->d;
        if (!nm || NIL_P(nm)) continue;
        for (long i = 0; i < RARRAY_LEN(nm); i++) {
            VALUE s = RARRAY_AREF(nm, i);
            ID id = rb_sym2id(s);
            if (!rb_is_local_id(id)) continue;
            if (!RTEST(rb_ary_includes(a, s))) rb_ary_push(a, s);
        }
    }
    return a;
}
static VALUE binding_local_variables(VALUE self) { return env_local_names(get_binding(self)->env); }
static VALUE binding_receiver(VALUE self) { return get_binding(self)->self; }
static VALUE binding_source_location(VALUE self) {
    rb13_binding_t *b = get_binding(self);
    return rb_ary_new_from_args(2, b->file, INT2FIX(b->line));
}
static VALUE binding_dup(VALUE self) {
    rb13_binding_t *b = get_binding(self);
    VALUE n = binding_alloc(b->self, b->env, b->cref, RSTRING_PTR(rb13_str_cstr(b->file)), b->line, NULL);
    get_binding(n)->frame = b->frame;
    get_binding(n)->frame_tag = b->frame_tag;
    return n;
}
static VALUE f_local_variables(VALUE self) {
    (void)self;
    rb13_frame_t *f = rb13_th->cfp ? rb13_th->cfp->prev : NULL;
    while (f && (f->flags & FR_CFUNC)) f = f->prev;
    return f ? env_local_names(f->env) : rb_ary_new();
}
static VALUE f_eval(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 1, 4);
    VALUE src = argv[0];
    rb_string_value(&src);
    VALUE bind = argc > 1 ? argv[1] : Qnil;
    const char *file = argc > 2 && !NIL_P(argv[2]) ? RSTRING_PTR(rb13_str_cstr(rb_String(argv[2]))) : NULL;
    int line = argc > 3 ? NUM2INT(argv[3]) : 1;
    if (!NIL_P(bind)) {
        if (!rb_typeddata_is_kind_of(bind, &binding_type))
            rb_raise(rb_eTypeError, "wrong argument type %s (expected binding)", rb_obj_classname(bind));
        rb13_binding_t *b = get_binding(bind);
        rb13_frame_t *fr = b->frame && frame_active(b->frame_tag) ? b->frame : NULL;
        VALUE out = 0;
        VALUE r = eval_string_full(src, b->self, b->cref, b->env, fr, file ? file : RSTRING_PTR(rb13_str_cstr(b->file)),
                                   file ? line : (argc > 3 ? line : b->line), 0, &out);
        if (out) b->env = out;
        return r;
    }
    rb13_frame_t *f = rb13_th->cfp ? rb13_th->cfp->prev : NULL;
    while (f && (f->flags & FR_CFUNC)) f = f->prev;
    if (!f) return eval_string_full(src, self, top_cref, 0, NULL, file ? file : "(eval)", line, 0, NULL);
    return eval_string_full(src, f->self, f->cref, f->env, f, file ? file : "(eval)", line, 0, NULL);
}

/* ------------------------------------------------------------------ instance_eval / class_eval */
static VALUE eval_target_class(VALUE obj) {
    if (SPECIAL_CONST_P(obj)) {
        if (obj == Qnil || obj == Qtrue || obj == Qfalse) return rb_singleton_class(obj);
        return rb13_class_of(obj);
    }
    int t = BUILTIN_TYPE(obj);
    if (t == T_FLOAT || t == T_BIGNUM || t == T_SYMBOL) return rb13_class_of(obj);
    return rb_singleton_class(obj);
}
static VALUE yield_under(VALUE klass, VALUE self, int argc, const VALUE *argv, int class_scope) {
    rb13_block_t *blk = rb13_cur_block();
    if (!blk) rb_raise(rb_eLocalJumpError, "no block given (yield)");
    rb13_block_t *nb = blk;
    int lambda = 0;
    if (blk->kind == BLK_PROC) {
        nb = rb13_proc_block(blk->proc);
        lambda = rb13_proc_lambda(blk->proc) > 0;
    }
    if (nb->kind != BLK_NODE) return rb13_yield_blk(blk, argc, argv, Qnil, self, 1);
    rb13_block_t b = *nb;
    b.cref = rb13_cref_new(klass, nb->cref ? nb->cref : top_cref);
    return yield_node(&b, argc, argv, Qnil, self, 1, lambda, NULL, 0, 0, class_scope ? FR_CLASS : 0, NULL);
}
static VALUE eval_under(VALUE klass, VALUE self, int argc, const VALUE *argv, int class_scope) {
    rb13_check_arity(argc, 1, 3);
    VALUE src = argv[0];
    rb_string_value(&src);
    const char *file = argc > 1 ? RSTRING_PTR(rb13_str_cstr(rb_String(argv[1]))) : "(eval)";
    int line = argc > 2 ? NUM2INT(argv[2]) : 1;
    rb13_frame_t *f = rb13_th->cfp ? rb13_th->cfp->prev : NULL;
    while (f && (f->flags & FR_CFUNC)) f = f->prev;
    VALUE base = f && f->cref ? f->cref : top_cref;
    return eval_string_full(src, self, rb13_cref_new(klass, base), f ? f->env : 0, f, file, line,
                            class_scope ? FR_CLASS : 0, NULL);
}
VALUE rb_obj_instance_eval(int argc, const VALUE *argv, VALUE self) {
    VALUE klass = eval_target_class(self);
    if (rb_block_given_p()) {
        rb13_check_arity(argc, 0, 0);
        return yield_under(klass, self, 1, &self, 0);
    }
    if (argc == 0) rb_raise(rb_eArgError, "wrong number of arguments (given 0, expected 1..3)");
    return eval_under(klass, self, argc, argv, 0);
}
VALUE rb_obj_instance_exec(int argc, const VALUE *argv, VALUE self) {
    if (!rb_block_given_p()) rb_raise(rb_eLocalJumpError, "no block given (yield)");
    return yield_under(eval_target_class(self), self, argc, argv, 0);
}
VALUE rb_mod_module_eval(int argc, const VALUE *argv, VALUE mod) {
    if (rb_block_given_p()) {
        rb13_check_arity(argc, 0, 0);
        return yield_under(mod, mod, 1, &mod, 1);
    }
    if (argc == 0) rb_raise(rb_eArgError, "wrong number of arguments (given 0, expected 1..3)");
    return eval_under(mod, mod, argc, argv, 1);
}
VALUE rb_mod_module_exec(int argc, const VALUE *argv, VALUE mod) {
    if (!rb_block_given_p()) rb_raise(rb_eLocalJumpError, "no block given (yield)");
    return yield_under(mod, mod, argc, argv, 1);
}

/* ------------------------------------------------------------------ informação de nós (Method/Proc) */
static rargs *node_args(struct rnode *n, VALUE *names) {
    if (!n) return NULL;
    if (n->type == N_DEF || n->type == N_DEFS) { *names = n->a->v; return (rargs *)n->a->x; }
    if (n->type == N_LAMBDA) n = n->a;
    if (n->type == N_ITER) { *names = n->v; return (rargs *)n->x; }
    if (n->type == N_SCOPE) { *names = n->v; return (rargs *)n->x; }
    return NULL;
}
long rb13_node_arity(struct rnode *params, int *req, int *opt, int *rest, int *post, int *kw) {
    VALUE names = Qnil;
    rargs *ra = node_args(params, &names);
    *req = *opt = *rest = *post = *kw = 0;
    if (!ra) return 0;
    int reqkw = 0, optkw = 0;
    for (int i = 0; i < ra->nkw; i++) { if (ra->kw[i].dflt) optkw++; else reqkw++; }
    *req = ra->npre;
    *opt = ra->nopt;
    *rest = ra->rest >= 0;
    *post = ra->npost;
    *kw = ra->nkw;
    long r = ra->npre + ra->npost + (reqkw ? 1 : 0);
    if (ra->nopt || ra->rest >= 0 || (!reqkw && (optkw || ra->kwrest >= 0))) return -r - 1;
    return r;
}
VALUE rb13_node_location(struct rnode *n) {
    if (!n) return Qnil;
    return rb_ary_new_from_args(2, rb_str_new_cstr(n->file ? n->file : "(eval)"), INT2FIX(n->line));
}
static VALUE param_pair(const char *kind, ID name) {
    VALUE k = rb_id2sym(rb_intern(kind));
    return name ? rb_ary_new_from_args(2, k, rb_id2sym(name)) : rb_ary_new_from_args(1, k);
}
static ID name_at(VALUE names, int idx) {
    if (idx < 0 || NIL_P(names) || idx >= RARRAY_LEN(names)) return 0;
    return rb_sym2id(RARRAY_AREF(names, idx));
}
VALUE rb13_node_parameters(struct rnode *n, int lambda) {
    VALUE names = Qnil;
    rargs *ra = node_args(n, &names);
    VALUE a = rb_ary_new();
    if (!ra) return a;
    const char *reqk = lambda ? "req" : "opt";
    for (int i = 0; i < ra->npre; i++) rb_ary_push(a, param_pair(reqk, ra->pre[i].masgn ? 0 : ra->pre[i].name));
    for (int i = 0; i < ra->nopt; i++) rb_ary_push(a, param_pair("opt", ra->opt[i].name));
    if (ra->rest >= 0) rb_ary_push(a, param_pair("rest", ra->rest_anon ? 0 : name_at(names, ra->rest)));
    for (int i = 0; i < ra->npost; i++) rb_ary_push(a, param_pair(reqk, ra->post[i].masgn ? 0 : ra->post[i].name));
    for (int i = 0; i < ra->nkw; i++) rb_ary_push(a, param_pair(ra->kw[i].dflt ? "key" : "keyreq", ra->kw[i].name));
    if (ra->kwrest >= 0) rb_ary_push(a, param_pair("keyrest", ra->kwrest_anon ? 0 : name_at(names, ra->kwrest)));
    else if (ra->kwrest == -3) rb_ary_push(a, param_pair("nokey", 0));
    if (ra->block >= 0) rb_ary_push(a, param_pair("block", name_at(names, ra->block)));
    return a;
}

/* ------------------------------------------------------------------ Proc */
extern const rb_data_type_t rb13_proc_type;
static VALUE proc_s_new(int argc, const VALUE *argv, VALUE klass) {
    rb13_block_t *b = rb13_cur_block();
    if (!b) rb_raise(rb_eArgError, "tried to create Proc object without a block");
    VALUE p = rb13_proc_new_from_block(b, b->kind == BLK_PROC ? rb13_proc_lambda(b->proc) : 0);
    if (klass != rb_cProc) {
        rb13_block_t *pb = rb13_proc_block(p);
        p = rb13_proc_new_from_block(pb, rb13_proc_lambda(p));
        RBASIC(p)->klass = klass;
    }
    rb_obj_call_init(p, argc, argv);
    return p;
}
static VALUE proc_call(int argc, const VALUE *argv, VALUE self) {
    return rb13_proc_call_args(self, argc, argv, rb13_cur_block());
}
static VALUE proc_to_proc(VALUE self) { return self; }
static VALUE proc_lambda_p(VALUE self) { return rb_proc_lambda_p(self); }
static VALUE proc_arity(VALUE self) { return INT2FIX(rb_proc_arity(self)); }
static VALUE proc_parameters(VALUE self) {
    rb13_block_t *b = rb13_proc_block(self);
    if (b->kind == BLK_NODE) return rb13_node_parameters(b->node, rb13_proc_lambda(self) > 0);
    if (b->kind == BLK_PROC) return rb_funcall(b->proc, rb_intern("parameters"), 0);
    VALUE m = rb13_proc_method(self);
    if (!NIL_P(m)) return rb_funcall(m, rb_intern("parameters"), 0);
    return rb_ary_new_from_args(1, rb_ary_new_from_args(1, rb_id2sym(rb_intern("rest"))));
}
static VALUE proc_source_location(VALUE self) {
    rb13_block_t *b = rb13_proc_block(self);
    if (b->kind == BLK_NODE) return rb13_node_location(b->node);
    VALUE m = rb13_proc_method(self);
    if (!NIL_P(m)) return rb_funcall(m, rb_intern("source_location"), 0);
    return Qnil;
}
static VALUE proc_binding(VALUE self) {
    rb13_block_t *b = rb13_proc_block(self);
    if (b->kind != BLK_NODE) rb_raise(rb_eArgError, "Can't create Binding from C level Proc");
    rb13_frame_t *fr = b->home && frame_active(b->home_tag) ? b->home : NULL;
    return binding_alloc(b->self, b->env, b->cref, b->node->file, b->node->line, fr);
}
static VALUE proc_inspect(VALUE self) {
    rb13_block_t *b = rb13_proc_block(self);
    VALUE s = rb_sprintf("#<%s:%p", rb_obj_classname(self), (void *)self);
    if (b->kind == BLK_NODE) rb_str_append(s, rb_sprintf("@%s:%d", b->node->file ? b->node->file : "(eval)", b->node->line));
    else if (b->kind == BLK_SYM) rb_str_append(s, rb_sprintf("(&:%s)", rb_id2name(b->sym)));
    if (rb13_proc_lambda(self) > 0) rb_str_cat_cstr(s, " (lambda)");
    rb_str_cat_cstr(s, ">");
    return s;
}
static VALUE curry_call(VALUE y, VALUE data, int argc, const VALUE *argv, VALUE blk) {
    (void)y;
    VALUE proc = RARRAY_AREF(data, 0);
    long arity = FIX2LONG(RARRAY_AREF(data, 1));
    VALUE args = rb_ary_dup(RARRAY_AREF(data, 2));
    rb_ary_cat(args, argv, argc);
    if (RARRAY_LEN(args) >= arity) {
        rb13_block_t b, *bp = NULL;
        if (!NIL_P(blk) && blk) { memset(&b, 0, sizeof b); b.kind = BLK_PROC; b.proc = blk; bp = &b; }
        return rb13_proc_call_args(proc, (int)RARRAY_LEN(args), RARRAY_PTR(args), bp);
    }
    VALUE nd = rb_ary_new_from_args(3, proc, RARRAY_AREF(data, 1), args);
    VALUE np = rb_proc_new(curry_call, nd);
    rb13_proc_set_lambda(np, 1);
    rb_gc_register_mark_object(nd);
    return np;
}
static VALUE proc_curry(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 0, 1);
    int a = rb_proc_arity(self);
    long arity;
    int lambda = rb13_proc_lambda(self) > 0;
    if (argc) {
        arity = NUM2LONG(argv[0]);
        if (lambda) {
            int req = a < 0 ? -a - 1 : a;
            if ((a >= 0 && arity != a) || (a < 0 && arity < req))
                rb_raise(rb_eArgError, "wrong number of arguments (given %ld, expected %d%s)", arity, req, a < 0 ? "+" : "");
        }
    } else arity = a < 0 ? -a - 1 : a;
    VALUE nd = rb_ary_new_from_args(3, self, LONG2FIX(arity), rb_ary_new());
    rb_gc_register_mark_object(nd);
    VALUE np = rb_proc_new(curry_call, nd);
    rb13_proc_set_lambda(np, 1);
    return np;
}
static VALUE compose_call(VALUE y, VALUE data, int argc, const VALUE *argv, VALUE blk) {
    (void)y; (void)blk;
    VALUE first = RARRAY_AREF(data, 0), second = RARRAY_AREF(data, 1);
    VALUE mid = rb_funcallv(first, rb13_id_call, argc, argv);
    return rb_funcallv(second, rb13_id_call, 1, &mid);
}
static VALUE proc_compose_right(VALUE self, VALUE g) {
    VALUE d = rb_ary_new_from_args(2, self, g);
    rb_gc_register_mark_object(d);
    VALUE p = rb_proc_new(compose_call, d);
    rb13_proc_set_lambda(p, 1);
    return p;
}
static VALUE proc_compose_left(VALUE self, VALUE g) {
    VALUE d = rb_ary_new_from_args(2, g, self);
    rb_gc_register_mark_object(d);
    VALUE p = rb_proc_new(compose_call, d);
    rb13_proc_set_lambda(p, 1);
    return p;
}
static VALUE proc_hash(VALUE self) {
    rb13_block_t *b = rb13_proc_block(self);
    return LONG2FIX((long)(((uintptr_t)b->node ^ (uintptr_t)b->env ^ (uintptr_t)b->func) >> 3));
}
static VALUE proc_eq(VALUE self, VALUE o) {
    if (self == o) return Qtrue;
    if (!RTEST(rb_obj_is_proc(o))) return Qfalse;
    rb13_block_t *a = rb13_proc_block(self), *b = rb13_proc_block(o);
    return RB_BOOL(a->kind == b->kind && a->node == b->node && a->env == b->env && a->func == b->func && a->data == b->data &&
                   rb13_proc_lambda(self) == rb13_proc_lambda(o));
}

/* ------------------------------------------------------------------ __method__, __dir__ */
static rb13_frame_t *caller_method_frame(void) {
    rb13_frame_t *f = rb13_th->cfp ? rb13_th->cfp->prev : NULL;
    for (; f; f = f->prev) {
        if (f->flags & FR_CFUNC) continue;
        if (f->me) return f;
        if (f->flags & FR_BLOCK) {
            if (f->cur_blk && f->cur_blk->home && frame_active(f->cur_blk->home_tag)) return f->cur_blk->home->me ? f->cur_blk->home : NULL;
            continue;
        }
        return NULL;
    }
    return NULL;
}
static VALUE f_method_name(VALUE self) {
    (void)self;
    rb13_frame_t *f = caller_method_frame();
    return f && f->me ? rb_id2sym(f->me->orig_name) : Qnil;
}
static VALUE f_callee_name(VALUE self) {
    (void)self;
    rb13_frame_t *f = caller_method_frame();
    return f && f->me ? rb_id2sym(f->mid ? f->mid : f->me->name) : Qnil;
}

/* ------------------------------------------------------------------ caminhos */
static VALUE path_join_norm(const char *base, const char *rel) {
    VALUE s;
    if (rel[0] == '/') s = rb_str_new_cstr(rel);
    else {
        s = rb_str_new_cstr(base);
        if (RSTRING_LEN(s) == 0 || RSTRING_PTR(s)[RSTRING_LEN(s) - 1] != '/') rb_str_cat(s, "/", 1);
        rb_str_cat_cstr(s, rel);
    }
    /* tira . e .. */
    s = rb13_str_cstr(s);
    const char *p = RSTRING_PTR(s);
    long n = RSTRING_LEN(s);
    VALUE parts = rb_ary_new();
    long i = 0;
    while (i < n) {
        while (i < n && p[i] == '/') i++;
        long j = i;
        while (j < n && p[j] != '/') j++;
        if (j > i) {
            long len = j - i;
            if (len == 1 && p[i] == '.') {}
            else if (len == 2 && p[i] == '.' && p[i + 1] == '.') { if (RARRAY_LEN(parts)) rb_ary_pop(parts); }
            else rb_ary_push(parts, rb_str_new(p + i, len));
        }
        i = j;
    }
    VALUE out = rb_str_new(0, 0);
    for (long k = 0; k < RARRAY_LEN(parts); k++) { rb_str_cat(out, "/", 1); rb_str_append(out, RARRAY_AREF(parts, k)); }
    if (RSTRING_LEN(out) == 0) rb_str_cat(out, "/", 1);
    return rb13_str_cstr(out);
}
static VALUE cwd_str(void) {
    char buf[4096];
    if (!getcwd(buf, sizeof buf)) return rb_str_new_cstr("/");
    return rb_str_new_cstr(buf);
}
static VALUE expand(const char *p) {
    if (p[0] == '/') return path_join_norm("/", p);
    if (p[0] == '~' && (p[1] == '/' || !p[1])) {
        const char *h = getenv("HOME");
        return path_join_norm(h ? h : "/", p[1] ? p + 2 : "");
    }
    return path_join_norm(RSTRING_PTR(rb13_str_cstr(cwd_str())), p);
}
static VALUE dirname_of(VALUE path) {
    const char *p = RSTRING_PTR(path);
    long n = RSTRING_LEN(path);
    while (n > 1 && p[n - 1] == '/') n--;
    while (n > 0 && p[n - 1] != '/') n--;
    while (n > 1 && p[n - 1] == '/') n--;
    if (n == 0) return rb_str_new_cstr(".");
    return rb_str_new(p, n);
}
static VALUE f_dir(VALUE self) {
    (void)self;
    rb13_frame_t *f = rb13_th->cfp ? rb13_th->cfp->prev : NULL;
    while (f && (f->flags & FR_CFUNC)) f = f->prev;
    const char *file = f && f->file ? f->file : NULL;
    if (!file || !strcmp(file, "(eval)") || !strcmp(file, "-e") || !strcmp(file, "-")) return Qnil;
    return dirname_of(expand(file));
}

/* ------------------------------------------------------------------ require / load */
#define RB13_R_OK 4
static int readable(VALUE path) { return access(RSTRING_PTR(rb13_str_cstr(path)), RB13_R_OK) == 0; }
static VALUE read_file(const char *path) {
    int fd = open(path, 0);
    if (fd < 0) return Qnil;
    VALUE s = rb_str_new(0, 0);
    char buf[16384];
    for (;;) {
        long n = read(fd, buf, sizeof buf);
        if (n < 0) { close(fd); return Qnil; }
        if (n == 0) break;
        rb_str_cat(s, buf, n);
    }
    close(fd);
    rb13_enc_set_idx(s, ENCI_UTF8);
    return s;
}
static VALUE path_of(VALUE fname) {
    if (STRING_P(fname)) return fname;
    VALUE p = rb_check_funcall(fname, rb_intern("to_path"), 0, NULL);
    if (p != Qundef && STRING_P(p)) return p;
    return rb_String(fname);
}
static int has_ext(const char *p, const char *ext) {
    size_t a = strlen(p), b = strlen(ext);
    return a > b && !strcmp(p + a - b, ext);
}
static int feature_loaded(VALUE path) {
    for (long i = 0; i < RARRAY_LEN(rb13_loaded_features); i++)
        if (rb13_obj_equal(RARRAY_AREF(rb13_loaded_features, i), path)) return 1;
    return 0;
}
int rb_feature_provided(const char *feature, const char **loading) {
    if (loading) *loading = NULL;
    size_t fl = strlen(feature);
    static const char *exts[] = {"", ".rb", ".so", ".bundle", ".o", ".dylib", 0};
    for (long i = 0; i < RARRAY_LEN(rb13_loaded_features); i++) {
        VALUE e = RARRAY_AREF(rb13_loaded_features, i);
        if (!STRING_P(e)) continue;
        const char *s = RSTRING_PTR(rb13_str_cstr(e));
        size_t sl = (size_t)RSTRING_LEN(e);
        for (int k = 0; exts[k]; k++) {
            size_t el = strlen(exts[k]);
            if (sl < fl + el) continue;
            if (memcmp(s + sl - el, exts[k], el)) continue;
            const char *stem = s + sl - el - fl;
            if (memcmp(stem, feature, fl)) continue;
            if (stem == s || stem[-1] == '/') return 1;
        }
    }
    for (long i = 0; i < RARRAY_LEN(loading_now); i++) {
        VALUE e = RARRAY_AREF(loading_now, i);
        if (has_ext(RSTRING_PTR(rb13_str_cstr(e)), feature)) { if (loading) *loading = RSTRING_PTR(e); return 1; }
    }
    return 0;
}
int rb_provided(const char *feature) { return rb_feature_provided(feature, NULL); }
void rb_provide(const char *feature) {
    VALUE s = rb_str_new_cstr(feature);
    if (!feature_loaded(s)) rb_ary_push(rb13_loaded_features, rb_str_freeze(s));
}
static VALUE search_feature(VALUE name, int *is_ext) {
    const char *n = RSTRING_PTR(rb13_str_cstr(name));
    *is_ext = 0;
    static const char *exts[] = {".rb", ".bundle", ".so", 0};
    int explicit_ext = has_ext(n, ".rb") || has_ext(n, ".so") || has_ext(n, ".bundle");
    int absolute = n[0] == '/' || n[0] == '~' || !strncmp(n, "./", 2) || !strncmp(n, "../", 3);
    VALUE dirs = absolute ? rb_ary_new_from_args(1, rb_str_new_cstr("")) : rb13_load_path;
    for (long i = 0; i < RARRAY_LEN(dirs); i++) {
        VALUE base;
        if (absolute) base = expand(n);
        else {
            VALUE d = rb_String(RARRAY_AREF(dirs, i));
            base = path_join_norm(RSTRING_PTR(rb13_str_cstr(expand(RSTRING_PTR(rb13_str_cstr(d))))), n);
        }
        if (explicit_ext) {
            if (readable(base)) { *is_ext = !has_ext(n, ".rb"); return base; }
            continue;
        }
        for (int k = 0; exts[k]; k++) {
            VALUE p = rb_str_dup(base);
            rb_str_cat_cstr(p, exts[k]);
            if (readable(p)) { *is_ext = k > 0; return rb13_str_cstr(p); }
        }
    }
    return Qnil;
}
static void load_error(VALUE name) __attribute__((noreturn));
static void load_error(VALUE name) {
    VALUE e = rb_exc_new_str(rb_eLoadError, rb_sprintf("cannot load such file -- %s", RSTRING_PTR(rb13_str_cstr(name))));
    rb_ivar_set(e, rb_intern("@path"), name);
    rb_exc_raise(e);
}
static void load_extension(VALUE path) {
    const char *p = RSTRING_PTR(path);
    void *h = dlopen(p, 0x2 | 0x8);
    if (!h) {
        const char *er = dlerror();
        VALUE e = rb_exc_new_str(rb_eLoadError, rb_sprintf("%s - %s", er ? er : "dlopen failed", p));
        rb_ivar_set(e, rb_intern("@path"), path);
        rb_exc_raise(e);
    }
    const char *b = strrchr(p, '/');
    b = b ? b + 1 : p;
    const char *dot = strchr(b, '.');
    long bl = dot ? (long)(dot - b) : (long)strlen(b);
    char sym[512];
    snprintf(sym, sizeof sym, "Init_%.*s", (int)bl, b);
    void (*init)(void) = (void (*)(void))dlsym(h, sym);
    if (!init) {
        VALUE e = rb_exc_new_str(rb_eLoadError, rb_sprintf("%s: undefined symbol %s", p, sym));
        rb_ivar_set(e, rb_intern("@path"), path);
        rb_exc_raise(e);
    }
    init();
}
VALUE rb13_load_file(const char *path, int wrap) {
    VALUE src = read_file(path);
    if (NIL_P(src)) load_error(rb_str_new_cstr(path));
    rnode *sc = parse_or_raise(src, path, 1, Qnil);
    if (wrap) {
        VALUE mod = rb_module_new();
        VALUE self = rb_obj_clone(rb13_top_self);
        rb_extend_object(self, mod);
        return run_toplevel(sc, self, rb13_cref_new(mod, top_cref));
    }
    return run_toplevel(sc, rb13_top_self, top_cref);
}
typedef struct { VALUE path; int ext; } reqarg;
static VALUE require_body(VALUE a) {
    reqarg *r = (reqarg *)a;
    if (r->ext) load_extension(r->path);
    else rb13_load_file(RSTRING_PTR(r->path), 0);
    return Qnil;
}
static VALUE require_done(VALUE a) {
    reqarg *r = (reqarg *)a;
    for (long i = RARRAY_LEN(loading_now) - 1; i >= 0; i--)
        if (rb13_obj_equal(RARRAY_AREF(loading_now, i), r->path)) { rb_ary_delete_at(loading_now, i); break; }
    return Qnil;
}
VALUE rb_f_require(VALUE self, VALUE fname) {
    (void)self;
    VALUE name = path_of(fname);
    rb_string_value(&name);
    const char *n = RSTRING_PTR(rb13_str_cstr(name));
    if (!(n[0] == '/' || n[0] == '.' || n[0] == '~') && rb_feature_provided(n, NULL)) return Qfalse;
    int ext;
    VALUE path = search_feature(name, &ext);
    if (NIL_P(path)) load_error(name);
    if (feature_loaded(path)) return Qfalse;
    for (long i = 0; i < RARRAY_LEN(loading_now); i++)
        if (rb13_obj_equal(RARRAY_AREF(loading_now, i), path)) {
            rb_warn("loading in progress, circular require considered harmful - %s", RSTRING_PTR(path));
            return Qfalse;
        }
    rb_ary_push(loading_now, path);
    reqarg r = {path, ext};
    rb_ensure(require_body, (VALUE)&r, require_done, (VALUE)&r);
    rb_ary_push(rb13_loaded_features, rb_str_freeze(rb_str_dup(path)));
    return Qtrue;
}
VALUE rb_require(const char *feature) { return rb_f_require(rb13_top_self, rb_str_new_cstr(feature)); }
VALUE rb_require_safe(VALUE fname, int safe) { (void)safe; return rb_f_require(rb13_top_self, fname); }
static VALUE f_require(VALUE self, VALUE fname) { return rb_f_require(self, fname); }
static VALUE f_require_relative(VALUE self, VALUE fname) {
    rb13_frame_t *f = rb13_th->cfp ? rb13_th->cfp->prev : NULL;
    while (f && (f->flags & FR_CFUNC)) f = f->prev;
    const char *file = f && f->file ? f->file : NULL;
    if (!file || !strcmp(file, "(eval)") || !strcmp(file, "-e")) rb_raise(rb_eLoadError, "cannot infer basepath");
    VALUE name = path_of(fname);
    rb_string_value(&name);
    VALUE dir = dirname_of(expand(file));
    VALUE full = path_join_norm(RSTRING_PTR(rb13_str_cstr(dir)), RSTRING_PTR(rb13_str_cstr(name)));
    return rb_f_require(self, full);
}
void rb_load(VALUE fname, int wrap) {
    VALUE name = path_of(fname);
    rb_string_value(&name);
    const char *n = RSTRING_PTR(rb13_str_cstr(name));
    VALUE path = Qnil;
    VALUE direct = expand(n);
    if (readable(direct)) path = direct;
    else if (n[0] != '/') {
        for (long i = 0; i < RARRAY_LEN(rb13_load_path); i++) {
            VALUE d = rb_String(RARRAY_AREF(rb13_load_path, i));
            VALUE p = path_join_norm(RSTRING_PTR(rb13_str_cstr(expand(RSTRING_PTR(rb13_str_cstr(d))))), n);
            if (readable(p)) { path = p; break; }
        }
    }
    if (NIL_P(path)) load_error(name);
    rb13_load_file(RSTRING_PTR(path), wrap);
}
typedef struct { VALUE f; int wrap; } loadarg;
static VALUE load_i(VALUE a) { loadarg *l = (loadarg *)a; rb_load(l->f, l->wrap); return Qnil; }
void rb_load_protect(VALUE fname, int wrap, int *state) {
    loadarg l = {fname, wrap};
    rb_protect(load_i, (VALUE)&l, state);
}
static VALUE f_load(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 1, 2);
    rb_load(argv[0], argc > 1 && RTEST(argv[1]));
    return Qtrue;
}
/* rb_load_file: analisa o arquivo e devolve a árvore (o "nó" que ruby_run_node executa) ou NULL */
void *rb_load_file_str(VALUE fname) {
    VALUE name = path_of(fname);
    VALUE src = read_file(RSTRING_PTR(rb13_str_cstr(name)));
    if (NIL_P(src)) {
        rb13_th->errinfo = rb_exc_new_str(rb_eLoadError, rb_sprintf("cannot load such file -- %s", RSTRING_PTR(name)));
        return NULL;
    }
    VALUE err = Qnil;
    src = rb13_str_cstr(src);
    rnode *sc = rb13_parse(RSTRING_PTR(src), RSTRING_LEN(src), RSTRING_PTR(name), 1, &err);
    if (!sc) rb13_th->errinfo = err;
    return sc;
}
void *rb_load_file(const char *file) { return rb_load_file_str(rb_str_new_cstr(file)); }
/* para ruby_run_node / ruby_exec_node (ruby_onda13_misc.c) */
VALUE rb13_run_parsed(void *node) {
    if (!node) return Qnil;
    return run_toplevel((rnode *)node, rb13_top_self, top_cref);
}
void *rb13_parse_string_node(VALUE src, const char *file) {
    VALUE err = Qnil;
    src = rb13_str_cstr(src);
    rnode *sc = rb13_parse(RSTRING_PTR(src), RSTRING_LEN(src), file, 1, &err);
    if (!sc) rb13_th->errinfo = err;
    return sc;
}

/* ------------------------------------------------------------------ globais do eval */
static VALUE gv_errinfo(ID id, void *d, void *g) { (void)id; (void)d; (void)g; return rb13_th->errinfo; }
static void gv_errinfo_set(VALUE v, ID id, void *d, void *g) { (void)id; (void)d; (void)g; rb_set_errinfo(v); }
static VALUE gv_errat(ID id, void *d, void *g) {
    (void)id; (void)d; (void)g;
    VALUE e = rb13_th->errinfo;
    return NIL_P(e) ? Qnil : rb_funcall(e, rb_intern("backtrace"), 0);
}
static void gv_errat_set(VALUE v, ID id, void *d, void *g) {
    (void)id; (void)d; (void)g;
    VALUE e = rb13_th->errinfo;
    if (NIL_P(e)) rb_raise(rb_eArgError, "$! not set");
    rb_funcall(e, rb_intern("set_backtrace"), 1, v);
}
static VALUE gv_load_path(ID id, void *d, void *g) { (void)id; (void)d; (void)g; return rb13_load_path; }
static VALUE gv_features(ID id, void *d, void *g) { (void)id; (void)d; (void)g; return rb13_loaded_features; }
static void gv_ro(VALUE v, ID id, void *d, void *g) { (void)v; (void)d; (void)g; rb_name_error(id, "%s is a read-only variable", rb_id2name(id)); }

static VALUE main_to_s(VALUE self) { (void)self; return rb_str_new_cstr("main"); }
static VALUE main_public(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    return rb_funcallv(rb_cObject, rb_intern("public"), argc, argv);
}
static VALUE main_private(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    if (argc == 0) {
        rb13_frame_t *f = rb13_th->cfp ? rb13_th->cfp->prev : NULL;
        while (f && (f->flags & FR_CFUNC)) f = f->prev;
        if (f && (f->flags & FR_TOP)) f->visi = VIS_PRIVATE;
        return Qnil;
    }
    return rb_funcallv(rb_cObject, rb_intern("private"), argc, argv);
}
static VALUE main_include(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    return rb_funcallv(rb_cObject, rb_intern("include"), argc, argv);
}
static VALUE main_define_method(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    return rb_funcall_passing_block(rb_cObject, rb_intern("define_method"), argc, argv);
}

void rb13_init_eval(void) {
    id_star = rb_intern("*");
    id_dstar = rb_intern("**");
    id_backquote = rb_intern("`");
    id_names = rb_intern("names");
    id_aref = rb_intern("[]");
    id_exit_value = rb_intern("@exit_value");
    id_reason = rb_intern("@reason");
    top_cref = rb13_cref_new(rb_cObject, 0);
    rb_gc_register_mark_object(top_cref);
    if (!rb13_top_self) {
        rb13_top_self = rb_obj_alloc(rb_cObject);
        rb_define_singleton_method(rb13_top_self, "to_s", (VALUE(*)())main_to_s, 0);
        rb_define_singleton_method(rb13_top_self, "inspect", (VALUE(*)())main_to_s, 0);
        rb_define_singleton_method(rb13_top_self, "public", (VALUE(*)())main_public, -1);
        rb_define_singleton_method(rb13_top_self, "private", (VALUE(*)())main_private, -1);
        rb_define_singleton_method(rb13_top_self, "include", (VALUE(*)())main_include, -1);
        rb_define_singleton_method(rb13_top_self, "define_method", (VALUE(*)())main_define_method, -1);
    }
    rb13_loaded_features = rb_ary_new();
    rb_gc_register_mark_object(rb13_loaded_features);
    rb13_load_path = rb_ary_new();
    rb_gc_register_mark_object(rb13_load_path);
    loading_now = rb_ary_new();
    rb_gc_register_mark_object(loading_now);
    static const char *builtin[] = {"enumerator.so", "thread.rb", "rational.so", "complex.so", "fiber.so", "set.rb", "time.rb", 0};
    for (int i = 0; builtin[i]; i++) rb_ary_push(rb13_loaded_features, rb_str_freeze(rb_str_new_cstr(builtin[i])));

    rb_cProc = rb_define_class("Proc", rb_cObject);
    rb_undef_alloc_func(rb_cProc);
    rb_define_singleton_method(rb_cProc, "new", (VALUE(*)())proc_s_new, -1);
    rb_define_method(rb_cProc, "call", (VALUE(*)())proc_call, -1);
    rb_define_method(rb_cProc, "()", (VALUE(*)())proc_call, -1);
    rb_define_method(rb_cProc, "[]", (VALUE(*)())proc_call, -1);
    rb_define_method(rb_cProc, "===", (VALUE(*)())proc_call, -1);
    rb_define_method(rb_cProc, "yield", (VALUE(*)())proc_call, -1);
    rb_define_method(rb_cProc, "to_proc", (VALUE(*)())proc_to_proc, 0);
    rb_define_method(rb_cProc, "lambda?", (VALUE(*)())proc_lambda_p, 0);
    rb_define_method(rb_cProc, "arity", (VALUE(*)())proc_arity, 0);
    rb_define_method(rb_cProc, "parameters", (VALUE(*)())proc_parameters, 0);
    rb_define_method(rb_cProc, "source_location", (VALUE(*)())proc_source_location, 0);
    rb_define_method(rb_cProc, "binding", (VALUE(*)())proc_binding, 0);
    rb_define_method(rb_cProc, "curry", (VALUE(*)())proc_curry, -1);
    rb_define_method(rb_cProc, ">>", (VALUE(*)())proc_compose_right, 1);
    rb_define_method(rb_cProc, "<<", (VALUE(*)())proc_compose_left, 1);
    rb_define_method(rb_cProc, "hash", (VALUE(*)())proc_hash, 0);
    rb_define_method(rb_cProc, "==", (VALUE(*)())proc_eq, 1);
    rb_define_method(rb_cProc, "eql?", (VALUE(*)())proc_eq, 1);
    rb_define_method(rb_cProc, "to_s", (VALUE(*)())proc_inspect, 0);
    rb_define_method(rb_cProc, "inspect", (VALUE(*)())proc_inspect, 0);

    rb_cBinding = rb_define_class("Binding", rb_cObject);
    rb_undef_alloc_func(rb_cBinding);
    rb_undef_method(RBASIC(rb_cBinding)->klass, "new");
    rb_define_method(rb_cBinding, "eval", (VALUE(*)())binding_eval, -1);
    rb_define_method(rb_cBinding, "local_variable_get", (VALUE(*)())binding_lvar_get, 1);
    rb_define_method(rb_cBinding, "local_variable_set", (VALUE(*)())binding_lvar_set, 2);
    rb_define_method(rb_cBinding, "local_variable_defined?", (VALUE(*)())binding_lvar_defined, 1);
    rb_define_method(rb_cBinding, "local_variables", (VALUE(*)())binding_local_variables, 0);
    rb_define_method(rb_cBinding, "receiver", (VALUE(*)())binding_receiver, 0);
    rb_define_method(rb_cBinding, "source_location", (VALUE(*)())binding_source_location, 0);
    rb_define_method(rb_cBinding, "dup", (VALUE(*)())binding_dup, 0);
    rb_define_method(rb_cBinding, "clone", (VALUE(*)())binding_dup, 0);

    rb_define_global_function("eval", (VALUE(*)())f_eval, -1);
    rb_define_global_function("binding", (VALUE(*)())f_binding, 0);
    rb_define_global_function("local_variables", (VALUE(*)())f_local_variables, 0);
    rb_define_global_function("require", (VALUE(*)())f_require, 1);
    rb_define_global_function("require_relative", (VALUE(*)())f_require_relative, 1);
    rb_define_global_function("load", (VALUE(*)())f_load, -1);
    rb_define_global_function("at_exit", (VALUE(*)())f_at_exit, 0);
    rb_define_global_function("__method__", (VALUE(*)())f_method_name, 0);
    rb_define_global_function("__callee__", (VALUE(*)())f_callee_name, 0);
    rb_define_global_function("__dir__", (VALUE(*)())f_dir, 0);
    rb_define_method(rb_cBasicObject, "instance_eval", (VALUE(*)())rb_obj_instance_eval, -1);
    rb_define_method(rb_cBasicObject, "instance_exec", (VALUE(*)())rb_obj_instance_exec, -1);
    rb_define_method(rb_cModule, "module_eval", (VALUE(*)())rb_mod_module_eval, -1);
    rb_define_method(rb_cModule, "class_eval", (VALUE(*)())rb_mod_module_eval, -1);
    rb_define_method(rb_cModule, "module_exec", (VALUE(*)())rb_mod_module_exec, -1);
    rb_define_method(rb_cModule, "class_exec", (VALUE(*)())rb_mod_module_exec, -1);

    rb_define_virtual_variable("$!", (VALUE(*)())gv_errinfo, (void (*)())gv_errinfo_set);
    rb_define_virtual_variable("$@", (VALUE(*)())gv_errat, (void (*)())gv_errat_set);
    rb_define_virtual_variable("$LOAD_PATH", (VALUE(*)())gv_load_path, (void (*)())gv_ro);
    rb_define_virtual_variable("$:", (VALUE(*)())gv_load_path, (void (*)())gv_ro);
    rb_define_virtual_variable("$-I", (VALUE(*)())gv_load_path, (void (*)())gv_ro);
    rb_define_virtual_variable("$LOADED_FEATURES", (VALUE(*)())gv_features, (void (*)())gv_ro);
    rb_define_virtual_variable("$\"", (VALUE(*)())gv_features, (void (*)())gv_ro);

    toplevel_binding = binding_alloc(rb13_top_self, env_new3(0, 0, rb_ary_new()), top_cref, "<main>", 1, NULL);
    rb_gc_register_mark_object(toplevel_binding);
    rb_define_global_const("TOPLEVEL_BINDING", toplevel_binding);
}
