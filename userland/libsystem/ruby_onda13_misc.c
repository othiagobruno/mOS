/*
 * mOS libSystem — Ruby.framework (onda 13): o resto do runtime e as entradas de embutir. GC e ObjectSpace, Set (o
 * set.rb como classe em C, guardando um @hash como o original), Thread::Backtrace::Location e caller_locations,
 * Marshal no formato 4.8 (com rb_marshal_define_compat), ENV, as funções de $SAFE do 2.6, Float#rationalize em C,
 * rb_singleton_class_clone, ARGV/$0, as constantes RUBY_* e ruby_init/setup/options/run_node/cleanup e companhia.
 * Código original do mOS.
 */
#include "ruby_onda13.h"

VALUE rb_mGC, rb_argv0;
static VALUE mObjectSpace, cSet, cLocation, argv_ary, script_name, envobj;
static int origargc;
static char **origargv;

int rb_scan_args(int argc, const VALUE *argv, const char *fmt, ...);
void rb_exit(int status) __attribute__((noreturn));
VALUE rb_rational_num(VALUE r);
VALUE rb_rational_den(VALUE r);
long rb13_each_object(int (*fn)(VALUE, void *), void *arg);
long rb13_gc_live(void);
VALUE rb_gc_start(void);
size_t rb_gc_count(void);
VALUE rb_gc_enable(void);
VALUE rb_gc_disable(void);
size_t rb_gc_stat(VALUE key);
VALUE rb_gc_latest_gc_info(VALUE key);
VALUE rb_define_finalizer(VALUE obj, VALUE block);
VALUE rb_undefine_finalizer(VALUE obj);
void rb_gc_call_finalizer_at_exit(void);
void *rb13_gc_pending_stack_base(void);
void rb_exec_end_proc(void);
void rb_trap_exit(void);
void ruby_sig_finalize(void);
void rb13_io_flush_all(void);
VALUE rb13_run_parsed(void *node);
void *rb13_parse_string_node(VALUE src, const char *file);
VALUE rb_struct_members(VALUE s);
VALUE rb_struct_s_members(VALUE klass);
VALUE rb_path_to_class(VALUE path);
VALUE rb_obj_instance_variables(VALUE obj);
int rb_reg_options(VALUE re);
void rb_clear_method_cache_by_class(VALUE klass);
void rb_singleton_class_attached(VALUE klass, VALUE obj);
extern VALUE rb_cRange;
VALUE rb_hash_set_ifnone(VALUE h, VALUE ifnone);
VALUE rb_ary_sort_bang(VALUE a);
int rb_safe_level(void);
ID rb_frame_this_func(void);
VALUE rb_thread_kill(VALUE th);
VALUE rb_enumeratorize_with_size(VALUE obj, VALUE meth, int argc, const VALUE *argv, VALUE (*size_fn)(VALUE, VALUE, VALUE));
void rb_eof_error(void) __attribute__((noreturn));
ID rb_intern_str(VALUE s);
void rb_sys_fail_str(VALUE msg) __attribute__((noreturn));
VALUE rb_require(const char *feature);
VALUE rb13_gvar_get(ID id);
void *pthread_get_stackaddr_np(rb13_pthread_t t);
extern char **environ;
int setenv(const char *n, const char *v, int o);
int unsetenv(const char *n);
char *getenv(const char *n);
int memset_s(void *s, size_t smax, int c, size_t n);
void setprogname(const char *n);
void exit(int) __attribute__((noreturn));
double strtod(const char *s, char **e);

/* ------------------------------------------------------------------ versão (Ruby 2.6.10 do macOS) */
#if defined(__aarch64__)
#define RB13_PLATFORM "universal.arm64e-darwin"
#else
#define RB13_PLATFORM "universal.x86_64-darwin"
#endif
const int ruby_api_version[3] = {2, 6, 0};
const char ruby_version[] = "2.6.10";
const char ruby_release_date[] = "2022-04-12";
const char ruby_platform[] = RB13_PLATFORM;
const int ruby_patchlevel = 210;
const char ruby_engine[] = "ruby";
const char ruby_description[] = "ruby 2.6.10p210 (2022-04-12 revision 67958) [" RB13_PLATFORM "]";
const char ruby_copyright[] = "ruby - Copyright (C) 1993-2022 Yukihiro Matsumoto";

/* ------------------------------------------------------------------ GC e ObjectSpace */
static VALUE gc_start_m(int argc, const VALUE *argv, VALUE self) { (void)argc; (void)argv; (void)self; rb_gc_start(); return Qnil; }
static VALUE gc_enable_m(VALUE self) { (void)self; return rb_gc_enable(); }
static VALUE gc_disable_m(VALUE self) { (void)self; return rb_gc_disable(); }
static VALUE gc_count_m(VALUE self) { (void)self; return LONG2NUM((long)rb_gc_count()); }
static VALUE gc_stat_m(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 0, 1);
    if (argc && SYMBOL_P(argv[0])) return LONG2NUM((long)rb_gc_stat(argv[0]));
    VALUE h = argc && HASH_P(argv[0]) ? argv[0] : rb_hash_new();
    rb_gc_stat(h);
    return h;
}
static VALUE gc_latest_m(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 0, 1);
    return rb_gc_latest_gc_info(argc ? argv[0] : rb_hash_new());
}
static int gc_stress;
static VALUE gc_stress_get(VALUE self) { (void)self; return RB_BOOL(gc_stress); }
static VALUE gc_stress_set(VALUE self, VALUE v) { (void)self; gc_stress = RTEST(v); return v; }
static VALUE gc_compact_like(VALUE self) { (void)self; rb_gc_start(); return Qnil; }

typedef struct { VALUE mod; long n; } eoarg;
static int each_obj_i(VALUE v, void *a) {
    eoarg *e = a;
    if (!NIL_P(e->mod) && !RTEST(rb_obj_is_kind_of(v, e->mod))) return 0;
    int t = BUILTIN_TYPE(v);
    if (t == T_DATA || t == T_NODE || t == T_ZOMBIE) {
        if (NIL_P(e->mod)) return 0;
    }
    if (!RBASIC(v)->klass) return 0;
    e->n++;
    rb_yield(v);
    return 0;
}
static VALUE os_each_object(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 0, 1);
    if (!rb_block_given_p()) return rb_enumeratorize(self, ID2SYM(rb_intern("each_object")), argc, argv);
    eoarg e = {argc ? argv[0] : Qnil, 0};
    rb13_each_object(each_obj_i, &e);
    return LONG2NUM(e.n);
}
static VALUE os_garbage_collect(int argc, const VALUE *argv, VALUE self) { return gc_start_m(argc, argv, self); }
static VALUE os_define_finalizer(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 1, 2);
    VALUE blk = argc > 1 ? argv[1] : rb_block_proc();
    if (!rb_respond_to(blk, rb13_id_call)) rb_raise(rb_eArgError, "wrong type argument %s (should be callable)", rb_obj_classname(blk));
    if (SPECIAL_CONST_P(argv[0]) || FLOAT_P(argv[0])) rb_raise(rb_eArgError, "cannot define finalizer for %s", rb_obj_classname(argv[0]));
    rb_check_frozen(argv[0]);
    rb_define_finalizer(argv[0], blk);
    VALUE a[2] = {INT2FIX(0), blk};
    return rb_ary_new_from_values(2, a);
}
static VALUE os_undefine_finalizer(VALUE self, VALUE obj) { (void)self; return rb_undefine_finalizer(obj); }
static int count_i(VALUE v, void *a) {
    VALUE h = (VALUE)a;
    static const char *names[] = {"T_NONE", "T_OBJECT", "T_CLASS", "T_MODULE", "T_FLOAT", "T_STRING", "T_REGEXP",
                                  "T_ARRAY", "T_HASH", "T_STRUCT", "T_BIGNUM", "T_FILE", "T_DATA", "T_MATCH",
                                  "T_COMPLEX", "T_RATIONAL"};
    int t = BUILTIN_TYPE(v);
    const char *n = t < 16 ? names[t] : t == T_SYMBOL ? "T_SYMBOL" : t == T_ICLASS ? "T_ICLASS" : "T_IMEMO";
    VALUE k = ID2SYM(rb_intern(n));
    VALUE c = rb_hash_lookup2(h, k, INT2FIX(0));
    rb_hash_aset(h, k, LONG2NUM(FIX2LONG(c) + 1));
    return 0;
}
static VALUE os_count_objects(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 0, 1);
    VALUE h = argc && HASH_P(argv[0]) ? argv[0] : rb_hash_new();
    long total = (long)rb_gc_stat(ID2SYM(rb_intern("heap_available_slots")));
    long live = rb13_gc_live();
    rb_hash_aset(h, ID2SYM(rb_intern("TOTAL")), LONG2NUM(total));
    rb_hash_aset(h, ID2SYM(rb_intern("FREE")), LONG2NUM(total - live));
    rb13_each_object(count_i, (void *)h);
    return h;
}
typedef struct { VALUE want, found; } idarg;
static int id2ref_i(VALUE v, void *a) {
    idarg *x = a;
    if (v == x->want) { x->found = v; return 1; }
    return 0;
}
static VALUE os_id2ref(VALUE self, VALUE id) {
    (void)self;
    VALUE n = rb_to_int(id);
    if (FIXNUM_P(n)) {
        long l = FIX2LONG(n);
        if (l & 1) return LONG2FIX((l - 1) / 2);                 /* Integer: 2n+1 */
        if (l == (long)Qnil || l == (long)Qtrue || l == (long)Qfalse) return (VALUE)l;
        if ((l & 3) == 2 || (l & 0xff) == 0x0c) return (VALUE)l; /* flonum e símbolo estático */
        idarg x = {(VALUE)((unsigned long)l / 2 << 3), Qundef};
        rb13_each_object(id2ref_i, &x);
        if (x.found != Qundef) return x.found;
    }
    rb_raise(rb_eRangeError, "%s is not id value", RSTRING_PTR(rb_inspect(id)));
}

/* ------------------------------------------------------------------ Set */
static ID id_hash_iv;
static VALUE set_hash(VALUE s) {
    VALUE h = rb_ivar_get(s, id_hash_iv);
    if (NIL_P(h)) { h = rb_hash_new(); rb_ivar_set(s, id_hash_iv, h); }
    return h;
}
static int is_set(VALUE v) { return RTEST(rb_obj_is_kind_of(v, cSet)); }
static VALUE set_add(VALUE s, VALUE o) {
    rb_check_frozen(s);
    rb_hash_aset(set_hash(s), o, Qtrue);
    return s;
}
static VALUE enum_each_add(VALUE v, VALUE s, int argc, const VALUE *argv, VALUE blockarg) { (void)argc; (void)argv; (void)blockarg; return set_add(s, v); }
static VALUE enum_each_add_blk(VALUE v, VALUE s, int argc, const VALUE *argv, VALUE blockarg) { (void)argc; (void)argv; (void)blockarg; return set_add(s, rb_yield(v)); }
static void set_merge_enum(VALUE s, VALUE e, int with_blk) {
    if (is_set(e)) {
        VALUE keys = rb_funcall(set_hash(e), rb13_id_keys, 0);
        for (long i = 0; i < RARRAY_LEN(keys); i++) set_add(s, with_blk ? rb_yield(RARRAY_AREF(keys, i)) : RARRAY_AREF(keys, i));
        return;
    }
    if (TYPE_P(e, T_ARRAY)) {
        for (long i = 0; i < RARRAY_LEN(e); i++) set_add(s, with_blk ? rb_yield(RARRAY_AREF(e, i)) : RARRAY_AREF(e, i));
        return;
    }
    if (!rb_respond_to(e, rb_intern("each_entry")) && !rb_respond_to(e, rb_intern("each")))
        rb_raise(rb_eArgError, "value must be enumerable");
    rb_block_call(e, rb_respond_to(e, rb_intern("each_entry")) ? rb_intern("each_entry") : rb_intern("each"), 0, NULL,
                  with_blk ? enum_each_add_blk : enum_each_add, s);
}
static VALUE set_initialize(int argc, const VALUE *argv, VALUE s) {
    rb13_check_arity(argc, 0, 1);
    rb_ivar_set(s, id_hash_iv, rb_hash_new());
    if (argc && !NIL_P(argv[0])) set_merge_enum(s, argv[0], rb_block_given_p());
    return s;
}
static VALUE set_s_create(int argc, const VALUE *argv, VALUE klass) {
    VALUE s = rb_obj_alloc(klass);
    rb_ivar_set(s, id_hash_iv, rb_hash_new());
    for (int i = 0; i < argc; i++) set_add(s, argv[i]);
    return s;
}
static VALUE set_new_like(VALUE s) {
    VALUE n = rb_obj_alloc(rb_obj_class(s));
    VALUE h = rb_hash_new();
    if (RBASIC(set_hash(s))->flags & FL_HASH_COMPARE_BY_ID) rb_funcall(h, rb_intern("compare_by_identity"), 0);
    rb_ivar_set(n, id_hash_iv, h);
    return n;
}
static VALUE set_init_copy(VALUE s, VALUE o) {
    rb_ivar_set(s, id_hash_iv, rb_obj_dup(set_hash(o)));
    return s;
}
static VALUE set_freeze(VALUE s) { rb_obj_freeze(set_hash(s)); return rb_obj_freeze(s); }
static VALUE set_size(VALUE s) { return rb_funcall(set_hash(s), rb_intern("size"), 0); }
static VALUE set_empty_p(VALUE s) { return RB_BOOL(FIX2LONG(set_size(s)) == 0); }
static VALUE set_to_a(VALUE s) { return rb_funcall(set_hash(s), rb13_id_keys, 0); }
static VALUE set_include_p(VALUE s, VALUE o) { return RB_BOOL(rb_hash_lookup2(set_hash(s), o, Qundef) != Qundef); }
static VALUE set_add_p(VALUE s, VALUE o) {
    if (RTEST(set_include_p(s, o))) return Qnil;
    return set_add(s, o);
}
static VALUE set_delete(VALUE s, VALUE o) {
    rb_check_frozen(s);
    rb_funcall(set_hash(s), rb_intern("delete"), 1, o);
    return s;
}
static VALUE set_delete_p(VALUE s, VALUE o) {
    if (!RTEST(set_include_p(s, o))) return Qnil;
    return set_delete(s, o);
}
static VALUE set_size_fn(VALUE s, VALUE a, VALUE e) { (void)a; (void)e; return set_size(s); }
static VALUE set_each(VALUE s) {
    if (!rb_block_given_p()) return rb_enumeratorize_with_size(s, ID2SYM(rb_intern("each")), 0, NULL, set_size_fn);
    VALUE keys = set_to_a(s);
    for (long i = 0; i < RARRAY_LEN(keys); i++) rb_yield(RARRAY_AREF(keys, i));
    return s;
}
static VALUE set_clear(VALUE s) { rb_check_frozen(s); rb_funcall(set_hash(s), rb_intern("clear"), 0); return s; }
static VALUE set_replace(VALUE s, VALUE e) {
    rb_check_frozen(s);
    if (is_set(e)) { rb_ivar_set(s, id_hash_iv, rb_obj_dup(set_hash(e))); return s; }
    set_clear(s);
    set_merge_enum(s, e, 0);
    return s;
}
static VALUE set_merge(VALUE s, VALUE e) { rb_check_frozen(s); set_merge_enum(s, e, 0); return s; }
static VALUE set_subtract(VALUE s, VALUE e) {
    rb_check_frozen(s);
    VALUE t = set_new_like(s);
    set_merge_enum(t, e, 0);
    VALUE keys = set_to_a(t);
    for (long i = 0; i < RARRAY_LEN(keys); i++) set_delete(s, RARRAY_AREF(keys, i));
    return s;
}
static VALUE set_dup_of(VALUE s) {
    VALUE n = set_new_like(s);
    rb_ivar_set(n, id_hash_iv, rb_obj_dup(set_hash(s)));
    return n;
}
static VALUE set_union(VALUE s, VALUE e) { VALUE n = set_dup_of(s); set_merge_enum(n, e, 0); return n; }
static VALUE set_difference(VALUE s, VALUE e) { return set_subtract(set_dup_of(s), e); }
static VALUE set_intersection(VALUE s, VALUE e) {
    VALUE t = set_new_like(s), n = set_new_like(s);
    set_merge_enum(t, e, 0);
    VALUE keys = set_to_a(t);
    for (long i = 0; i < RARRAY_LEN(keys); i++)
        if (RTEST(set_include_p(s, RARRAY_AREF(keys, i)))) set_add(n, RARRAY_AREF(keys, i));
    return n;
}
static VALUE set_xor(VALUE s, VALUE e) {
    VALUE n = set_new_like(s);
    set_merge_enum(n, e, 0);
    VALUE keys = set_to_a(s);
    for (long i = 0; i < RARRAY_LEN(keys); i++) {
        VALUE k = RARRAY_AREF(keys, i);
        if (RTEST(set_include_p(n, k))) set_delete(n, k);
        else set_add(n, k);
    }
    return n;
}
static void need_set(VALUE o) { if (!is_set(o)) rb_raise(rb_eArgError, "value must be a set"); }
static int subset_of(VALUE a, VALUE b) {
    VALUE keys = set_to_a(a);
    for (long i = 0; i < RARRAY_LEN(keys); i++) if (!RTEST(set_include_p(b, RARRAY_AREF(keys, i)))) return 0;
    return 1;
}
static long ssize(VALUE s) { return FIX2LONG(set_size(s)); }
static VALUE set_subset_p(VALUE s, VALUE o) { need_set(o); return RB_BOOL(ssize(s) <= ssize(o) && subset_of(s, o)); }
static VALUE set_superset_p(VALUE s, VALUE o) { need_set(o); return RB_BOOL(ssize(s) >= ssize(o) && subset_of(o, s)); }
static VALUE set_psubset_p(VALUE s, VALUE o) { need_set(o); return RB_BOOL(ssize(s) < ssize(o) && subset_of(s, o)); }
static VALUE set_psuperset_p(VALUE s, VALUE o) { need_set(o); return RB_BOOL(ssize(s) > ssize(o) && subset_of(o, s)); }
static VALUE set_cmp(VALUE s, VALUE o) {
    if (!is_set(o)) return Qnil;
    if (ssize(s) == ssize(o)) return subset_of(s, o) ? INT2FIX(0) : Qnil;
    if (ssize(s) < ssize(o)) return subset_of(s, o) ? INT2FIX(-1) : Qnil;
    return subset_of(o, s) ? INT2FIX(1) : Qnil;
}
static VALUE set_intersect_p(VALUE s, VALUE o) {
    need_set(o);
    VALUE a = ssize(s) < ssize(o) ? s : o, b = a == s ? o : s;
    VALUE keys = set_to_a(a);
    for (long i = 0; i < RARRAY_LEN(keys); i++) if (RTEST(set_include_p(b, RARRAY_AREF(keys, i)))) return Qtrue;
    return Qfalse;
}
static VALUE set_disjoint_p(VALUE s, VALUE o) { return RB_BOOL(!RTEST(set_intersect_p(s, o))); }
static VALUE set_eq(VALUE s, VALUE o) {
    if (s == o) return Qtrue;
    if (!is_set(o) || ssize(s) != ssize(o)) return Qfalse;
    return RB_BOOL(subset_of(s, o));
}
static VALUE set_hash_m(VALUE s) { return rb_funcall(set_hash(s), rb_intern("hash"), 0); }
static VALUE set_eql(VALUE s, VALUE o) { return RB_BOOL(is_set(o) && rb_eql(set_hash(s), set_hash(o))); }
typedef enum { F_SELECT, F_REJECT, F_KEEP, F_DELETE } filt;
static VALUE set_filter(VALUE s, filt how, int bang) {
    rb_check_frozen(s);
    VALUE keys = set_to_a(s);
    long before = RARRAY_LEN(keys);
    for (long i = 0; i < RARRAY_LEN(keys); i++) {
        VALUE k = RARRAY_AREF(keys, i);
        int t = RTEST(rb_yield(k));
        int drop = (how == F_SELECT || how == F_KEEP) ? !t : t;
        if (drop) set_delete(s, k);
    }
    if (bang && ssize(s) == before) return Qnil;
    return s;
}
#define FILTM(name, how, bang) static VALUE set_##name(VALUE s) { \
    if (!rb_block_given_p()) return rb_enumeratorize(s, ID2SYM(rb_intern(#name)), 0, NULL); return set_filter(s, how, bang); }
FILTM(select_bang, F_SELECT, 1)
FILTM(reject_bang, F_REJECT, 1)
FILTM(keep_if, F_KEEP, 0)
FILTM(delete_if, F_DELETE, 0)
static VALUE set_map_bang(VALUE s) {
    if (!rb_block_given_p()) return rb_enumeratorize(s, ID2SYM(rb_intern("map!")), 0, NULL);
    rb_check_frozen(s);
    VALUE keys = set_to_a(s);
    VALUE n = set_new_like(s);
    for (long i = 0; i < RARRAY_LEN(keys); i++) set_add(n, rb_yield(RARRAY_AREF(keys, i)));
    rb_ivar_set(s, id_hash_iv, set_hash(n));
    return s;
}
static VALUE set_classify(VALUE s) {
    if (!rb_block_given_p()) return rb_enumeratorize(s, ID2SYM(rb_intern("classify")), 0, NULL);
    VALUE h = rb_hash_new();
    VALUE keys = set_to_a(s);
    for (long i = 0; i < RARRAY_LEN(keys); i++) {
        VALUE k = RARRAY_AREF(keys, i), c = rb_yield(k);
        VALUE g = rb_hash_lookup2(h, c, Qundef);
        if (g == Qundef) { g = set_new_like(s); rb_hash_aset(h, c, g); }
        set_add(g, k);
    }
    return h;
}
static void flatten_into(VALUE dst, VALUE src, VALUE seen) {
    VALUE keys = set_to_a(src);
    for (long i = 0; i < RARRAY_LEN(keys); i++) {
        VALUE k = RARRAY_AREF(keys, i);
        if (is_set(k)) {
            VALUE id = rb_obj_id(k);
            if (RTEST(rb_hash_lookup2(seen, id, Qfalse))) rb_raise(rb_eArgError, "tried to flatten recursive Set");
            rb_hash_aset(seen, id, Qtrue);
            flatten_into(dst, k, seen);
            rb_funcall(seen, rb_intern("delete"), 1, id);
        } else set_add(dst, k);
    }
}
static VALUE set_flatten(VALUE s) { VALUE n = set_new_like(s); flatten_into(n, s, rb_hash_new()); return n; }
static VALUE set_flatten_bang(VALUE s) {
    VALUE n = set_flatten(s);
    if (ssize(n) == ssize(s) && RTEST(set_eq(n, s))) return Qnil;
    rb_ivar_set(s, id_hash_iv, set_hash(n));
    return s;
}
static VALUE set_inspect_body(VALUE s, VALUE dummy, int rec) {
    (void)dummy;
    if (rec) return rb_sprintf("#<%s: {...}>", rb_obj_classname(s));
    VALUE str = rb_sprintf("#<%s: {", rb_obj_classname(s));
    VALUE keys = set_to_a(s);
    for (long i = 0; i < RARRAY_LEN(keys); i++) {
        if (i) rb_str_cat_cstr(str, ", ");
        rb_str_append(str, rb_inspect(RARRAY_AREF(keys, i)));
    }
    rb_str_cat_cstr(str, "}>");
    return str;
}
static VALUE set_inspect(VALUE s) { return rb_exec_recursive((VALUE(*)())set_inspect_body, s, Qnil); }
static VALUE set_to_set(int argc, const VALUE *argv, VALUE s) {
    rb13_check_arity(argc, 0, 1);
    VALUE klass = argc ? argv[0] : cSet;
    if (klass == rb_obj_class(s) && !rb_block_given_p()) return s;
    return rb_funcall_with_block(klass, rb_intern("new"), 1, &s, rb_block_given_p() ? rb_block_proc() : Qnil);
}
static VALUE set_compare_by_identity(VALUE s) {
    rb_check_frozen(s);
    rb_funcall(set_hash(s), rb_intern("compare_by_identity"), 0);
    return s;
}
static VALUE set_compare_by_identity_p(VALUE s) { return RB_BOOL(RBASIC(set_hash(s))->flags & FL_HASH_COMPARE_BY_ID); }
static VALUE set_reset(VALUE s) { rb_funcall(set_hash(s), rb_intern("rehash"), 0); return s; }
static VALUE enum_to_set(int argc, const VALUE *argv, VALUE e) {
    rb13_check_arity(argc, 0, 1);
    VALUE klass = argc ? argv[0] : cSet;
    return rb_funcall_with_block(klass, rb_intern("new"), 1, &e, rb_block_given_p() ? rb_block_proc() : Qnil);
}

/* ------------------------------------------------------------------ Thread::Backtrace::Location */
typedef struct { VALUE path, label; long lineno; } locdata;
static void loc_mark(void *p) { locdata *l = p; rb_gc_mark(l->path); rb_gc_mark(l->label); }
static size_t loc_size(const void *p) { (void)p; return sizeof(locdata); }
static const rb_data_type_t loc_type = {"backtrace_location", {loc_mark, RUBY_DEFAULT_FREE, loc_size, {0, 0}}, NULL, NULL, 0};
static locdata *get_loc(VALUE v) { return rb_check_typeddata(v, &loc_type); }
/* "arquivo:linha:in `rótulo'" */
static VALUE loc_from_string(VALUE s) {
    locdata *l = ruby_xcalloc(1, sizeof *l);
    VALUE obj = rb_data_typed_object_wrap(cLocation, l, &loc_type);
    const char *p = RSTRING_PTR(s);
    long n = RSTRING_LEN(s);
    long in = -1;
    for (long i = n - 5; i >= 0; i--) if (!memcmp(p + i, ":in `", 5)) { in = i; break; }
    long fl_end = in >= 0 ? in : n;
    long colon = -1;
    for (long i = fl_end - 1; i >= 0; i--) {
        if (p[i] == ':') { colon = i; break; }
        if (p[i] < '0' || p[i] > '9') break;
    }
    if (colon >= 0) {
        l->path = rb_str_new(p, colon);
        long ln = 0;
        for (long i = colon + 1; i < fl_end; i++) ln = ln * 10 + (p[i] - '0');
        l->lineno = ln;
    } else {
        l->path = rb_str_new(p, fl_end);
        l->lineno = 0;
    }
    if (in >= 0) {
        long st = in + 5, e = n;
        if (e > st && p[e - 1] == '\'') e--;
        l->label = rb_str_new(p + st, e - st);
    } else l->label = Qnil;
    return obj;
}
VALUE rb13_locations_from_backtrace(VALUE strs) {
    if (NIL_P(strs)) return Qnil;
    VALUE a = rb_ary_new_capa(RARRAY_LEN(strs));
    for (long i = 0; i < RARRAY_LEN(strs); i++) {
        VALUE s = RARRAY_AREF(strs, i);
        if (STRING_P(s)) rb_ary_push(a, loc_from_string(s));
    }
    return a;
}
static VALUE loc_path(VALUE self) { return get_loc(self)->path; }
static VALUE loc_lineno(VALUE self) { return LONG2NUM(get_loc(self)->lineno); }
static VALUE loc_label(VALUE self) { return get_loc(self)->label; }
static VALUE loc_base_label(VALUE self) {
    VALUE l = get_loc(self)->label;
    if (NIL_P(l)) return Qnil;
    const char *p = RSTRING_PTR(l);
    const char *in = strstr(p, " in ");
    if (in && (!strncmp(p, "block ", 6) || !strncmp(p, "rescue ", 7) || !strncmp(p, "ensure ", 7)))
        return rb_str_new_cstr(in + 4);
    return l;
}
static VALUE loc_absolute_path(VALUE self) {
    locdata *l = get_loc(self);
    if (NIL_P(l->path)) return Qnil;
    const char *p = RSTRING_PTR(l->path);
    if (p[0] == '(' || p[0] == '<') return Qnil;   /* (eval), <internal:...> */
    extern VALUE rb_file_expand_path(VALUE fname, VALUE dname);
    return rb_file_expand_path(l->path, Qnil);
}
static VALUE loc_to_s(VALUE self) {
    locdata *l = get_loc(self);
    VALUE s = rb_str_dup(l->path);
    if (l->lineno) rb_str_catf(s, ":%ld", l->lineno);
    if (!NIL_P(l->label)) {
        rb_str_cat_cstr(s, ":in `");
        rb_str_append(s, l->label);
        rb_str_cat_cstr(s, "'");
    }
    return s;
}
static VALUE loc_inspect(VALUE self) { return rb_inspect(loc_to_s(self)); }
static VALUE f_caller_locations(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 0, 2);
    long lev = 1, len = -1;
    VALUE rb_, re_;
    int excl = 0;
    if (argc == 1 && !FIXNUM_P(argv[0]) && rb_range_values(argv[0], &rb_, &re_, &excl)) {
        lev = NUM2LONG(rb_);
        if (!NIL_P(re_)) len = NUM2LONG(re_) - lev + (excl ? 0 : 1);
    } else {
        if (argc > 0) lev = NUM2LONG(argv[0]);
        if (argc > 1) len = NUM2LONG(argv[1]);
    }
    if (lev < 0) rb_raise(rb_eArgError, "negative level (%ld)", lev);
    if (argc > 1 && len < 0) rb_raise(rb_eArgError, "negative size (%ld)", len);
    VALUE bt = rb13_backtrace_ary(1);
    if (lev > RARRAY_LEN(bt)) return Qnil;
    VALUE r = rb_ary_subseq(bt, lev, len < 0 ? RARRAY_LEN(bt) : len);
    return rb13_locations_from_backtrace(NIL_P(r) ? rb_ary_new() : r);
}
static VALUE exc_backtrace_locations(VALUE exc) {
    VALUE bt = rb_funcall(exc, rb_intern("backtrace"), 0);
    return NIL_P(bt) ? Qnil : rb13_locations_from_backtrace(bt);
}

/* ------------------------------------------------------------------ Marshal 4.8 */
#define MARSHAL_MAJOR 4
#define MARSHAL_MINOR 8
typedef struct compat { VALUE newclass, oldclass; VALUE (*dumper)(VALUE); VALUE (*loader)(VALUE, VALUE); struct compat *next; } compat_t;
static compat_t *compats;
static VALUE compat_keep;
void rb_marshal_define_compat(VALUE newclass, VALUE oldclass, VALUE (*dumper)(VALUE), VALUE (*loader)(VALUE, VALUE)) {
    compat_t *c = calloc(1, sizeof *c);
    c->newclass = newclass;
    c->oldclass = oldclass;
    c->dumper = dumper;
    c->loader = loader;
    c->next = compats;
    compats = c;
    if (!compat_keep) { compat_keep = rb_ary_new(); rb_gc_register_mark_object(compat_keep); }
    rb_ary_push(compat_keep, newclass);
    rb_ary_push(compat_keep, oldclass);
}
static compat_t *compat_by_new(VALUE k) { for (compat_t *c = compats; c; c = c->next) if (c->newclass == k) return c; return NULL; }

typedef struct {
    VALUE str, dest;    /* buffer de saída e IO (ou Qnil) */
    st_table *syms, *data;
    int limit_on;
} wctx;
static void w_byte(wctx *w, int c) { char b = (char)c; rb_str_cat(w->str, &b, 1); }
static void w_long(wctx *w, long x) {
    char buf[9];
    int i;
    if (x == 0) { w_byte(w, 0); return; }
    if (0 < x && x < 123) { w_byte(w, (int)(x + 5)); return; }
    if (-124 < x && x < 0) { w_byte(w, (int)((x - 5) & 0xff)); return; }
    for (i = 1; i < 9; i++) {
        buf[i] = (char)(x & 0xff);
        x = x < 0 ? ~(~x >> 8) : x >> 8;
        if (x == 0) { buf[0] = (char)i; break; }
        if (x == -1) { buf[0] = (char)-i; break; }
    }
    rb_str_cat(w->str, buf, i + 1);
}
static void w_bytes(wctx *w, const char *p, long n) { w_long(w, n); rb_str_cat(w->str, p, n); }
static void w_symbol(wctx *w, VALUE sym);
static void w_object(wctx *w, VALUE obj, int limit);
static int enc_ivar_needed(VALUE obj) {
    int idx = rb13_enc_idx_of(obj);
    return idx != ENCI_ASCII8BIT;
}
static void w_encoding_ivar(wctx *w, VALUE obj) {
    int idx = rb13_enc_idx_of(obj);
    if (idx == ENCI_UTF8) { w_symbol(w, ID2SYM(rb_intern("E"))); w_object(w, Qtrue, -1); }
    else if (idx == ENCI_USASCII) { w_symbol(w, ID2SYM(rb_intern("E"))); w_object(w, Qfalse, -1); }
    else {
        w_symbol(w, ID2SYM(rb_intern("encoding")));
        const char *n = rb13_encs[idx] ? (const char *)rb13_encs[idx]->name : "ASCII-8BIT";
        VALUE s = rb_str_new_cstr(n);
        w_byte(w, '"');
        w_bytes(w, RSTRING_PTR(s), RSTRING_LEN(s));
    }
}
static void w_symbol(wctx *w, VALUE sym) {
    st_data_t num;
    if (st_lookup(w->syms, (st_data_t)sym, &num)) { w_byte(w, ';'); w_long(w, (long)num); return; }
    VALUE s = rb_sym2str(sym);
    int enc = enc_ivar_needed(s) && rb13_enc_idx_of(s) != ENCI_USASCII;
    /* símbolos ASCII não levam ivar de codificação */
    int ascii = 1;
    for (long i = 0; i < RSTRING_LEN(s); i++) if ((unsigned char)RSTRING_PTR(s)[i] >= 0x80) ascii = 0;
    if (ascii) enc = 0;
    if (enc) w_byte(w, 'I');
    w_byte(w, ':');
    w_bytes(w, RSTRING_PTR(s), RSTRING_LEN(s));
    st_add_direct(w->syms, (st_data_t)sym, w->syms->num_entries);
    if (enc) { w_long(w, 1); w_encoding_ivar(w, s); }
}
static void w_unique(wctx *w, VALUE klass) {
    VALUE path = rb_class_path(klass);
    const char *p = RSTRING_PTR(path);
    if (p[0] == '#') rb_raise(rb_eTypeError, "can't dump anonymous %s %s", TYPE_P(klass, T_CLASS) ? "class" : "module", p);
    w_symbol(w, ID2SYM(rb_intern_str(path)));
}
static void w_float(wctx *w, double d) {
    char buf[40];
    if (d != d) strcpy(buf, "nan");
    else if (d == 1.0 / 0.0) strcpy(buf, "inf");
    else if (d == -1.0 / 0.0) strcpy(buf, "-inf");
    else if (d == 0.0) strcpy(buf, (1.0 / d) < 0 ? "-0" : "0");
    else {
        /* a representação mais curta que volta ao mesmo double */
        for (int prec = 1; prec <= 17; prec++) {
            snprintf(buf, sizeof buf, "%.*g", prec, d);
            if (strtod(buf, NULL) == d) break;
        }
    }
    w_bytes(w, buf, (long)strlen(buf));
}
typedef struct { wctx *w; int limit; long count; } ivarg;
static int count_ivar_i(ID k, VALUE v, st_data_t a) { (void)k; (void)v; ((ivarg *)a)->count++; return ST_CONTINUE; }
static int w_ivar_i(ID k, VALUE v, st_data_t a) {
    ivarg *x = (ivarg *)a;
    w_symbol(x->w, ID2SYM(k));
    w_object(x->w, v, x->limit);
    return ST_CONTINUE;
}
static long ivar_count(VALUE obj) {
    ivarg x = {NULL, 0, 0};
    rb_ivar_foreach(obj, (int (*)())count_ivar_i, (st_data_t)&x);
    return x.count;
}
static void w_ivars(wctx *w, VALUE obj, int limit, int with_enc) {
    long n = ivar_count(obj);
    w_long(w, n + (with_enc ? 1 : 0));
    if (with_enc) w_encoding_ivar(w, obj);
    ivarg x = {w, limit, 0};
    rb_ivar_foreach(obj, (int (*)())w_ivar_i, (st_data_t)&x);
}
static void w_extended(wctx *w, VALUE klass, int check) {
    if (check && (RBASIC(klass)->flags & FL_SINGLETON)) {
        if (RCLASS_EXT(klass)->m_tbl && RCLASS_EXT(klass)->m_tbl->num_entries)
            rb_raise(rb_eTypeError, "singleton can't be dumped");
        klass = RCLASS_SUPER_RAW(klass);
    }
    while (TYPE_P(klass, T_ICLASS)) {
        VALUE mod = rb13_iclass_module(klass);
        w_byte(w, 'e');
        w_unique(w, mod);
        klass = RCLASS_SUPER_RAW(klass);
    }
}
static void w_class(wctx *w, int type, VALUE obj, int check) {
    VALUE klass = RBASIC(obj)->klass;
    w_extended(w, klass, check);
    w_byte(w, type);
    w_unique(w, rb_obj_class(obj));
}
static void w_uclass(wctx *w, VALUE obj, VALUE base) {
    VALUE klass = RBASIC(obj)->klass;
    w_extended(w, klass, 1);
    klass = rb_obj_class(obj);
    if (klass != base) { w_byte(w, 'C'); w_unique(w, klass); }
}
static int w_hash_i(VALUE k, VALUE v, VALUE a) {
    ivarg *x = (ivarg *)a;
    w_object(x->w, k, x->limit);
    w_object(x->w, v, x->limit);
    return ST_CONTINUE;
}
static void w_bignum(wctx *w, VALUE obj) {
    VALUE hex = rb_big2str(obj, 16);
    const char *p = RSTRING_PTR(hex);
    long n = RSTRING_LEN(hex);
    int neg = 0;
    if (n && p[0] == '-') { neg = 1; p++; n--; }
    long nbytes = (n + 1) / 2;
    long nshorts = (nbytes + 1) / 2;
    char *buf = ruby_xcalloc(nshorts * 2, 1);
    for (long i = 0; i < n; i++) {
        char c = p[n - 1 - i];
        int d = c >= 'a' ? c - 'a' + 10 : c >= 'A' ? c - 'A' + 10 : c - '0';
        buf[i / 2] |= (char)(d << ((i & 1) * 4));
    }
    w_byte(w, 'l');
    w_byte(w, neg ? '-' : '+');
    w_long(w, nshorts);
    rb_str_cat(w->str, buf, nshorts * 2);
    ruby_xfree(buf);
}
static void w_object(wctx *w, VALUE obj, int limit) {
    if (limit == 0) rb_raise(rb_eArgError, "exceed depth limit");
    if (limit > 0) limit--;
    if (NIL_P(obj)) { w_byte(w, '0'); return; }
    if (obj == Qtrue) { w_byte(w, 'T'); return; }
    if (obj == Qfalse) { w_byte(w, 'F'); return; }
    if (FIXNUM_P(obj)) {
        long v = FIX2LONG(obj);
        if (v >= -(1L << 30) && v < (1L << 30)) { w_byte(w, 'i'); w_long(w, v); return; }
        w_bignum(w, rb_int2big(v));
        return;
    }
    if (SYMBOL_P(obj)) { w_symbol(w, obj); return; }
    if (FLONUM_P(obj)) {
        st_add_direct(w->data, (st_data_t)obj, w->data->num_entries);
        w_byte(w, 'f');
        w_float(w, rb_float_value(obj));
        return;
    }
    st_data_t num;
    if (st_lookup(w->data, (st_data_t)obj, &num)) { w_byte(w, '@'); w_long(w, (long)num); return; }

    compat_t *cp = compat_by_new(rb_obj_class(obj));
    if (cp) {
        /* o objeto vai como 'o' da classe real, com as variáveis do objeto que o dumper devolve (como o marshal.c) */
        VALUE real = obj;
        st_add_direct(w->data, (st_data_t)real, w->data->num_entries);
        VALUE o = cp->dumper(real);
        if (SPECIAL_CONST_P(o) || BUILTIN_TYPE(o) != T_OBJECT)
            rb_raise(rb_eTypeError, "can't dump %s", rb_obj_classname(real));
        w_extended(w, RBASIC(real)->klass, 1);
        w_byte(w, 'o');
        w_unique(w, rb_obj_class(real));
        w_ivars(w, o, limit, 0);
        return;
    }
    if (rb_respond_to(obj, rb_intern("marshal_dump"))) {
        st_add_direct(w->data, (st_data_t)obj, w->data->num_entries);
        VALUE v = rb_funcall(obj, rb_intern("marshal_dump"), 0);
        w_class(w, 'U', obj, 0);
        w_object(w, v, limit);
        return;
    }
    if (rb_respond_to(obj, rb_intern("_dump"))) {
        VALUE v = rb_funcall(obj, rb_intern("_dump"), 1, INT2FIX(limit));
        if (!STRING_P(v)) rb_raise(rb_eTypeError, "_dump() must return string");
        int enc = enc_ivar_needed(v);
        long niv = ivar_count(v);
        if (enc || niv) w_byte(w, 'I');
        w_class(w, 'u', obj, 0);
        w_bytes(w, RSTRING_PTR(v), RSTRING_LEN(v));
        if (enc || niv) w_ivars(w, v, limit, enc);
        st_add_direct(w->data, (st_data_t)obj, w->data->num_entries);
        return;
    }
    st_add_direct(w->data, (st_data_t)obj, w->data->num_entries);
    int t = BUILTIN_TYPE(obj);
    int has_iv = (t != T_OBJECT && t != T_CLASS && t != T_MODULE) && (ivar_count(obj) > 0 || ((t == T_STRING || t == T_REGEXP) && enc_ivar_needed(obj)));
    if (has_iv) w_byte(w, 'I');
    ivarg x = {w, limit, 0};
    switch (t) {
    case T_CLASS:
        if (RBASIC(obj)->flags & FL_SINGLETON) rb_raise(rb_eTypeError, "singleton class can't be dumped");
        w_byte(w, 'c');
        { VALUE p = rb_class_path(obj); if (RSTRING_PTR(p)[0] == '#') rb_raise(rb_eTypeError, "can't dump anonymous class %s", RSTRING_PTR(p)); w_bytes(w, RSTRING_PTR(p), RSTRING_LEN(p)); }
        return;
    case T_MODULE:
        w_byte(w, 'm');
        { VALUE p = rb_class_path(obj); if (RSTRING_PTR(p)[0] == '#') rb_raise(rb_eTypeError, "can't dump anonymous module %s", RSTRING_PTR(p)); w_bytes(w, RSTRING_PTR(p), RSTRING_LEN(p)); }
        return;
    case T_FLOAT: w_byte(w, 'f'); w_float(w, rb_float_value(obj)); break;
    case T_BIGNUM: w_bignum(w, obj); break;
    case T_STRING:
        w_uclass(w, obj, rb_cString);
        w_byte(w, '"');
        w_bytes(w, RSTRING_PTR(obj), RSTRING_LEN(obj));
        break;
    case T_REGEXP: {
        w_uclass(w, obj, rb_cRegexp);
        w_byte(w, '/');
        VALUE src = RREGEXP(obj)->src;
        w_bytes(w, RSTRING_PTR(src), RSTRING_LEN(src));
        w_byte(w, rb_reg_options(obj) & 0xff);
        break;
    }
    case T_ARRAY:
        w_uclass(w, obj, rb_cArray);
        w_byte(w, '[');
        w_long(w, RARRAY_LEN(obj));
        for (long i = 0; i < RARRAY_LEN(obj); i++) w_object(w, RARRAY_AREF(obj, i), limit);
        break;
    case T_HASH: {
        w_uclass(w, obj, rb_cHash);
        struct RHash *h = (struct RHash *)obj;
        if (RBASIC(obj)->flags & FL_HASH_PROC_DEFAULT) rb_raise(rb_eTypeError, "can't dump hash with default proc");
        if (RBASIC(obj)->flags & FL_HASH_COMPARE_BY_ID) {
            /* o 2.6 não marca compare_by_identity no formato: vira hash comum */
        }
        w_byte(w, NIL_P(h->ifnone) || !h->ifnone ? '{' : '}');
        w_long(w, FIX2LONG(rb_funcall(obj, rb_intern("size"), 0)));
        rb_hash_foreach(obj, w_hash_i, (VALUE)&x);
        if (!(NIL_P(h->ifnone) || !h->ifnone)) w_object(w, h->ifnone, limit);
        break;
    }
    case T_STRUCT: {
        w_class(w, 'S', obj, 1);
        VALUE mem = rb_struct_members(obj);
        w_long(w, RARRAY_LEN(mem));
        for (long i = 0; i < RARRAY_LEN(mem); i++) {
            w_symbol(w, RARRAY_AREF(mem, i));
            w_object(w, RSTRUCT(obj)->ptr[i], limit);
        }
        break;
    }
    case T_OBJECT:
        w_class(w, 'o', obj, 1);
        w_ivars(w, obj, limit, 0);
        return;
    case T_DATA:
        if (!rb_respond_to(obj, rb_intern("_dump_data")))
            rb_raise(rb_eTypeError, "no _dump_data is defined for class %s", rb_obj_classname(obj));
        {
            VALUE v = rb_funcall(obj, rb_intern("_dump_data"), 0);
            w_class(w, 'd', obj, 1);
            w_object(w, v, limit);
        }
        break;
    default:
        rb_raise(rb_eTypeError, "can't dump %s", rb_obj_classname(obj));
    }
    if (has_iv) w_ivars(w, obj, limit, (t == T_STRING || t == T_REGEXP) && enc_ivar_needed(obj));
}
static VALUE marshal_dump_str(VALUE obj, int limit) {
    wctx w;
    w.str = rb_str_new(0, 0);
    w.dest = Qnil;
    w.syms = st_init_numtable();
    w.data = st_init_numtable();
    w_byte(&w, MARSHAL_MAJOR);
    w_byte(&w, MARSHAL_MINOR);
    rb13_tag_t tag;
    RB13_PUSH_TAG(tag);
    int st = RB13_EXEC_TAG(tag);
    if (st == 0) w_object(&w, obj, limit);
    RB13_POP_TAG(tag);
    st_free_table(w.syms);
    st_free_table(w.data);
    if (st) rb13_jump(st, tag.val, tag.target);
    rb_enc_associate_index(w.str, ENCI_ASCII8BIT);
    return w.str;
}
VALUE rb_marshal_dump(VALUE obj, VALUE port) {
    VALUE s = marshal_dump_str(obj, -1);
    if (NIL_P(port)) return s;
    rb_funcall(port, rb13_id_write, 1, s);
    return port;
}
static VALUE m_dump(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 1, 3);
    VALUE port = Qnil;
    int limit = -1;
    if (argc == 3) { port = argv[1]; if (!NIL_P(argv[2])) limit = NUM2INT(argv[2]); }
    else if (argc == 2) {
        if (FIXNUM_P(argv[1])) limit = (int)FIX2LONG(argv[1]);
        else if (NIL_P(argv[1])) { }
        else if (rb_respond_to(argv[1], rb13_id_write)) port = argv[1];
        else rb_raise(rb_eTypeError, "instance of IO needed");
    }
    VALUE s = marshal_dump_str(argv[0], limit);
    if (NIL_P(port)) return s;
    if (rb_respond_to(port, rb_intern("binmode"))) rb_funcall(port, rb_intern("binmode"), 0);
    rb_funcall(port, rb13_id_write, 1, s);
    return port;
}

typedef struct {
    VALUE src;            /* String ou IO */
    long pos;
    int is_io;
    VALUE syms, data;     /* Arrays */
    VALUE proc;
    int freeze;
} rctx;
static int r_byte(rctx *r) {
    if (r->is_io) {
        VALUE c = rb_funcall(r->src, rb_intern("getbyte"), 0);
        if (NIL_P(c)) rb_eof_error();
        return (int)FIX2LONG(c) & 0xff;
    }
    if (r->pos >= RSTRING_LEN(r->src)) rb_raise(rb_eArgError, "marshal data too short");
    return (unsigned char)RSTRING_PTR(r->src)[r->pos++];
}
static long r_long(rctx *r) {
    int c = (signed char)r_byte(r);
    if (c == 0) return 0;
    if (c > 0) {
        if (4 < c && c < 128) return c - 5;
        long x = 0;
        for (int i = 0; i < c; i++) x |= (long)r_byte(r) << (8 * i);
        return x;
    }
    if (-129 < c && c < -4) return c + 5;
    c = -c;
    long x = -1;
    for (int i = 0; i < c; i++) {
        x &= ~(0xffL << (8 * i));
        x |= (long)r_byte(r) << (8 * i);
    }
    return x;
}
static VALUE r_bytes0(rctx *r, long n) {
    if (n < 0) rb_raise(rb_eArgError, "marshal data too short");
    if (r->is_io) {
        if (n == 0) return rb_str_new(0, 0);
        VALUE s = rb_funcall(r->src, rb_intern("read"), 1, LONG2NUM(n));
        if (NIL_P(s) || RSTRING_LEN(s) < n) rb_raise(rb_eArgError, "marshal data too short");
        return s;
    }
    if (r->pos + n > RSTRING_LEN(r->src)) rb_raise(rb_eArgError, "marshal data too short");
    VALUE s = rb_str_new(RSTRING_PTR(r->src) + r->pos, n);
    r->pos += n;
    return s;
}
static VALUE r_bytes(rctx *r) { return r_bytes0(r, r_long(r)); }
static VALUE r_object0(rctx *r, int *ivp, VALUE extmod);
static VALUE r_object(rctx *r) { return r_object0(r, NULL, Qnil); }
static VALUE r_symreal(rctx *r, int ivar) {
    VALUE s = r_bytes(r);
    long idx = RARRAY_LEN(r->syms);
    rb_ary_push(r->syms, Qnil);
    int encidx = -1;
    if (ivar) {
        long n = r_long(r);
        while (n-- > 0) {
            VALUE k = r_object(r);
            VALUE v = r_object(r);
            const char *kn = rb_id2name(rb_sym2id(k));
            if (!strcmp(kn, "E")) encidx = RTEST(v) ? ENCI_UTF8 : ENCI_USASCII;
            else if (!strcmp(kn, "encoding") && STRING_P(v)) encidx = rb_enc_find_index(RSTRING_PTR(v));
        }
    }
    if (encidx >= 0) rb_enc_associate_index(s, encidx);
    VALUE sym = ID2SYM(rb_intern_str(s));
    rb_ary_store(r->syms, idx, sym);
    return sym;
}
static VALUE r_symbol(rctx *r) {
    int t = r_byte(r);
    if (t == 'I') {
        if (r_byte(r) != ':') rb_raise(rb_eArgError, "dump format error for symbol(0x%x)", t);
        return r_symreal(r, 1);
    }
    if (t == ':') return r_symreal(r, 0);
    if (t == ';') {
        long n = r_long(r);
        if (n < 0 || n >= RARRAY_LEN(r->syms)) rb_raise(rb_eArgError, "bad symbol");
        return RARRAY_AREF(r->syms, n);
    }
    rb_raise(rb_eArgError, "dump format error for symbol(0x%x)", t);
}
static VALUE path2class(VALUE sym, int want_module) {
    VALUE k = rb_path_to_class(rb_sym2str(sym));
    if (want_module == 1 && !TYPE_P(k, T_CLASS)) rb_raise(rb_eArgError, "%s does not refer to class", RSTRING_PTR(rb_sym2str(sym)));
    if (want_module == 2 && !TYPE_P(k, T_MODULE)) rb_raise(rb_eArgError, "%s does not refer to module", RSTRING_PTR(rb_sym2str(sym)));
    return k;
}
static long r_entry_reserve(rctx *r) { rb_ary_push(r->data, Qnil); return RARRAY_LEN(r->data) - 1; }
static VALUE r_entry_set(rctx *r, long idx, VALUE v) { rb_ary_store(r->data, idx, v); return v; }
static VALUE r_leave(rctx *r, VALUE v) {
    if (r->freeze && !SPECIAL_CONST_P(v) && !TYPE_P(v, T_CLASS) && !TYPE_P(v, T_MODULE)) {
        if (STRING_P(v)) v = rb_str_new_frozen(v);
        else rb_obj_freeze(v);
    }
    if (!NIL_P(r->proc)) {
        VALUE nv = rb_funcall(r->proc, rb13_id_call, 1, v);
        (void)nv;
    }
    return v;
}
static void r_ivars(rctx *r, VALUE obj) {
    long n = r_long(r);
    while (n-- > 0) {
        VALUE k = r_symbol(r);
        VALUE v = r_object(r);
        const char *kn = rb_id2name(rb_sym2id(k));
        if ((STRING_P(obj) || TYPE_P(obj, T_REGEXP)) && !strcmp(kn, "E")) {
            if (STRING_P(obj)) rb_enc_associate_index(obj, RTEST(v) ? ENCI_UTF8 : ENCI_USASCII);
        } else if ((STRING_P(obj) || TYPE_P(obj, T_REGEXP)) && !strcmp(kn, "encoding")) {
            if (STRING_P(obj) && STRING_P(v)) rb_enc_associate_index(obj, rb_enc_find_index(RSTRING_PTR(v)));
        } else rb_ivar_set(obj, rb_sym2id(k), v);
    }
}
static VALUE r_object0(rctx *r, int *ivp, VALUE extmod) {
    int type = r_byte(r);
    VALUE v = Qnil;
    long idx;
    switch (type) {
    case '0': return r_leave(r, Qnil);
    case 'T': return r_leave(r, Qtrue);
    case 'F': return r_leave(r, Qfalse);
    case 'i': return r_leave(r, LONG2NUM(r_long(r)));
    case ':': return r_symreal(r, 0);
    case ';': {
        long n = r_long(r);
        if (n < 0 || n >= RARRAY_LEN(r->syms)) rb_raise(rb_eArgError, "bad symbol");
        return RARRAY_AREF(r->syms, n);
    }
    case '@': {
        long n = r_long(r);
        if (n < 0 || n >= RARRAY_LEN(r->data)) rb_raise(rb_eArgError, "dump format error (unlinked)");
        v = RARRAY_AREF(r->data, n);
        if (!NIL_P(r->proc)) rb_funcall(r->proc, rb13_id_call, 1, v);
        return v;
    }
    case 'I': {
        int ivar = 1;
        int nt = (int)((r->is_io ? 0 : (r->pos < RSTRING_LEN(r->src) ? (unsigned char)RSTRING_PTR(r->src)[r->pos] : 0)));
        if (nt == ':') { r_byte(r); return r_symreal(r, 1); }
        v = r_object0(r, &ivar, extmod);
        if (ivar) r_ivars(r, v);
        return v;
    }
    case 'e': {
        VALUE m = path2class(r_symbol(r), 2);
        VALUE ext = NIL_P(extmod) ? rb_ary_new() : extmod;
        rb_ary_push(ext, m);
        v = r_object0(r, ivp, ext);
        for (long i = RARRAY_LEN(ext) - 1; i >= 0; i--) rb_extend_object(v, RARRAY_AREF(ext, i));
        return v;
    }
    case 'C': {
        VALUE k = path2class(r_symbol(r), 1);
        v = r_object0(r, ivp, extmod);
        if (TYPE_P(v, T_STRING) || TYPE_P(v, T_ARRAY) || TYPE_P(v, T_HASH) || TYPE_P(v, T_REGEXP)) {
            RBASIC(v)->klass = k;
            return v;
        }
        rb_raise(rb_eArgError, "dump format error (user class)");
    }
    case 'l': {
        int sign = r_byte(r);
        long ns = r_long(r);
        VALUE bytes = r_bytes0(r, ns * 2);
        const unsigned char *p = (const unsigned char *)RSTRING_PTR(bytes);
        VALUE hex = rb_str_new(0, 0);
        int started = 0;
        if (sign == '-') rb_str_cat(hex, "-", 1);
        for (long i = ns * 2 - 1; i >= 0; i--) {
            char b[3];
            snprintf(b, sizeof b, "%02x", p[i]);
            if (!started && p[i] == 0) continue;
            if (!started) { rb_str_cat_cstr(hex, b[0] == '0' ? b + 1 : b); started = 1; }
            else rb_str_cat(hex, b, 2);
        }
        if (!started) rb_str_cat(hex, "0", 1);
        v = rb_str_to_inum(hex, 16, 0);
        idx = r_entry_reserve(r);
        r_entry_set(r, idx, v);
        return r_leave(r, v);
    }
    case 'f': {
        VALUE s = r_bytes(r);
        const char *p = RSTRING_PTR(s);
        double d;
        if (!strcmp(p, "nan")) d = 0.0 / 0.0;
        else if (!strcmp(p, "inf")) d = 1.0 / 0.0;
        else if (!strcmp(p, "-inf")) d = -1.0 / 0.0;
        else d = strtod(p, NULL);
        v = rb_float_new(d);
        idx = r_entry_reserve(r);
        r_entry_set(r, idx, v);
        return r_leave(r, v);
    }
    case '"':
        v = r_bytes(r);
        idx = r_entry_reserve(r);
        r_entry_set(r, idx, v);
        if (ivp && *ivp) { r_ivars(r, v); *ivp = 0; }
        return r_leave(r, v);
    case '/': {
        VALUE src = r_bytes(r);
        int opts = r_byte(r);
        idx = r_entry_reserve(r);
        if (ivp && *ivp) { r_ivars(r, src); *ivp = 0; }
        v = rb_reg_new_str(src, opts);
        r_entry_set(r, idx, v);
        return r_leave(r, v);
    }
    case '[': {
        long n = r_long(r);
        v = rb_ary_new_capa(n);
        idx = r_entry_reserve(r);
        r_entry_set(r, idx, v);
        while (n-- > 0) rb_ary_push(v, r_object(r));
        return r_leave(r, v);
    }
    case '{': case '}': {
        long n = r_long(r);
        v = rb_hash_new();
        idx = r_entry_reserve(r);
        r_entry_set(r, idx, v);
        while (n-- > 0) {
            VALUE k = r_object(r);
            VALUE val = r_object(r);
            rb_hash_aset(v, k, val);
        }
        if (type == '}') rb_hash_set_ifnone(v, r_object(r));
        return r_leave(r, v);
    }
    case 'S': {
        VALUE k = path2class(r_symbol(r), 1);
        long n = r_long(r);
        idx = r_entry_reserve(r);
        VALUE mem = rb_struct_s_members(k);
        if (RARRAY_LEN(mem) != n) rb_raise(rb_eTypeError, "struct %s not compatible (struct size differs)", rb_class2name(k));
        VALUE vals = rb_ary_new_capa(n);
        for (long i = 0; i < n; i++) {
            VALUE sym = r_symbol(r);
            if (sym != RARRAY_AREF(mem, i))
                rb_raise(rb_eTypeError, "struct %s not compatible (:%s for :%s)", rb_class2name(k),
                         rb_id2name(rb_sym2id(sym)), rb_id2name(rb_sym2id(RARRAY_AREF(mem, i))));
            rb_ary_push(vals, r_object(r));
        }
        v = rb_obj_alloc(k);
        for (long i = 0; i < n; i++) rb_struct_aset(v, LONG2FIX(i), RARRAY_AREF(vals, i));
        r_entry_set(r, idx, v);
        return r_leave(r, v);
    }
    case 'u': {
        VALUE k = path2class(r_symbol(r), 0);
        VALUE data = r_bytes(r);
        if (ivp && *ivp) { r_ivars(r, data); *ivp = 0; }
        if (!rb_respond_to(k, rb_intern("_load"))) rb_raise(rb_eTypeError, "class %s needs to have method `_load'", rb_class2name(k));
        v = rb_funcall(k, rb_intern("_load"), 1, data);
        idx = r_entry_reserve(r);
        r_entry_set(r, idx, v);
        return r_leave(r, v);
    }
    case 'U': {
        VALUE k = path2class(r_symbol(r), 1);
        v = rb_obj_alloc(k);
        idx = r_entry_reserve(r);
        r_entry_set(r, idx, v);
        VALUE data = r_object(r);
        if (!rb_respond_to(v, rb_intern("marshal_load"))) rb_raise(rb_eTypeError, "instance of %s needs to have method `marshal_load'", rb_class2name(k));
        rb_funcall(v, rb_intern("marshal_load"), 1, data);
        return r_leave(r, v);
    }
    case 'o': {
        VALUE k = path2class(r_symbol(r), 1);
        compat_t *cp = compat_by_new(k);
        if (cp) {
            /* as variáveis vão para um objeto da classe antiga e o loader monta o real */
            VALUE real = rb_obj_alloc(k);
            idx = r_entry_reserve(r);
            r_entry_set(r, idx, real);
            v = rb_obj_alloc(cp->oldclass);
            r_ivars(r, v);
            cp->loader(real, v);
            return r_leave(r, real);
        }
        v = rb_obj_alloc(k);
        idx = r_entry_reserve(r);
        r_entry_set(r, idx, v);
        r_ivars(r, v);
        return r_leave(r, v);
    }
    case 'd': {
        VALUE k = path2class(r_symbol(r), 1);
        v = rb_obj_alloc(k);
        idx = r_entry_reserve(r);
        r_entry_set(r, idx, v);
        if (!rb_respond_to(v, rb_intern("_load_data"))) rb_raise(rb_eTypeError, "class %s needs to have instance method `_load_data'", rb_class2name(k));
        rb_funcall(v, rb_intern("_load_data"), 1, r_object(r));
        return r_leave(r, v);
    }
    case 'c': case 'm': case 'M': {
        VALUE s = r_bytes(r);
        v = path2class(ID2SYM(rb_intern_str(s)), type == 'c' ? 1 : type == 'm' ? 2 : 0);
        idx = r_entry_reserve(r);
        r_entry_set(r, idx, v);
        return r_leave(r, v);
    }
    default:
        rb_raise(rb_eArgError, "dump format error(0x%x)", type);
    }
}
static VALUE marshal_load_impl(VALUE port, VALUE proc, int freeze) {
    rctx r;
    r.pos = 0;
    r.proc = proc;
    r.freeze = freeze;
    r.syms = rb_ary_new();
    r.data = rb_ary_new();
    if (STRING_P(port)) { r.src = port; r.is_io = 0; }
    else if (rb_respond_to(port, rb_intern("getbyte")) && rb_respond_to(port, rb_intern("read"))) {
        r.src = port;
        r.is_io = 1;
        if (rb_respond_to(port, rb_intern("binmode"))) rb_funcall(port, rb_intern("binmode"), 0);
    } else if (rb_respond_to(port, rb_intern("to_str"))) { r.src = rb_string_value(&port); r.is_io = 0; }
    else rb_raise(rb_eTypeError, "instance of IO needed");
    int major = r_byte(&r), minor = r_byte(&r);
    if (major != MARSHAL_MAJOR || minor > MARSHAL_MINOR)
        rb_raise(rb_eTypeError, "incompatible marshal file format (can't be read)\n\tformat version %d.%d required; %d.%d given",
                 MARSHAL_MAJOR, MARSHAL_MINOR, major, minor);
    if (minor != MARSHAL_MINOR) rb_warn("incompatible marshal file format (can be read)\n\tformat version %d.%d required; %d.%d given", MARSHAL_MAJOR, MARSHAL_MINOR, major, minor);
    volatile VALUE keep1 = r.syms, keep2 = r.data, keep3 = r.src;
    VALUE v = r_object(&r);
    (void)keep1; (void)keep2; (void)keep3;
    return v;
}
VALUE rb_marshal_load(VALUE port) { return marshal_load_impl(port, Qnil, 0); }
static VALUE m_load(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 1, 3);
    VALUE proc = argc > 1 && !HASH_P(argv[1]) ? argv[1] : Qnil;
    int freeze = 0;
    if (argc > 1 && HASH_P(argv[argc - 1]))
        freeze = RTEST(rb_hash_lookup2(argv[argc - 1], ID2SYM(rb_intern("freeze")), Qfalse));
    return marshal_load_impl(argv[0], proc, freeze);
}

/* ------------------------------------------------------------------ ENV */
static VALUE env_str(const char *s) {
    VALUE v = rb_str_new_cstr(s);
    rb_obj_freeze(v);
    return v;
}
static const char *env_name(VALUE k) {
    k = rb_string_value(&k);
    const char *p = RSTRING_PTR(rb13_str_cstr(k));
    if ((long)strlen(p) != RSTRING_LEN(k)) rb_raise(rb_eArgError, "bad environment variable name: contains null byte");
    return p;
}
static VALUE env_aref(VALUE self, VALUE k) {
    (void)self;
    const char *v = getenv(env_name(k));
    return v ? env_str(v) : Qnil;
}
void ruby_setenv(const char *name, const char *value) {
    if (!name || !*name || strchr(name, '=')) {
        rb13_errno = 22;
        rb_sys_fail_str(rb_sprintf("setenv(%s)", name ? name : ""));
    }
    if (value) {
        if (setenv(name, value, 1)) rb_sys_fail_str(rb_sprintf("setenv(%s)", name));
    } else if (unsetenv(name)) rb_sys_fail_str(rb_sprintf("unsetenv(%s)", name));
}
void ruby_unsetenv(const char *name) { ruby_setenv(name, NULL); }
static VALUE env_aset(VALUE self, VALUE k, VALUE v) {
    (void)self;
    const char *n = env_name(k);
    if (NIL_P(v)) { ruby_setenv(n, NULL); return Qnil; }
    v = rb_string_value(&v);
    const char *s = RSTRING_PTR(rb13_str_cstr(v));
    if ((long)strlen(s) != RSTRING_LEN(v)) rb_raise(rb_eArgError, "bad environment variable value: contains null byte");
    ruby_setenv(n, s);
    return v;
}
static VALUE env_fetch(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 1, 2);
    VALUE v = env_aref(self, argv[0]);
    if (!NIL_P(v)) return v;
    if (rb_block_given_p()) return rb_yield(argv[0]);
    if (argc == 2) return argv[1];
    VALUE e = rb_exc_new_str(rb_eKeyError, rb_sprintf("key not found: %s", RSTRING_PTR(rb_inspect(argv[0]))));
    rb_exc_raise(e);
}
static VALUE env_key_p(VALUE self, VALUE k) { return RB_BOOL(!NIL_P(env_aref(self, k))); }
static VALUE env_delete(VALUE self, VALUE k) {
    VALUE old = env_aref(self, k);
    if (NIL_P(old)) return rb_block_given_p() ? rb_yield(k) : Qnil;
    ruby_setenv(env_name(k), NULL);
    return old;
}
static VALUE env_pairs(void) {
    VALUE a = rb_ary_new();
    for (char **e = environ; e && *e; e++) {
        const char *eq = strchr(*e, '=');
        if (!eq) continue;
        VALUE k = rb_str_new(*e, eq - *e);
        rb_obj_freeze(k);
        VALUE pr[2] = {k, env_str(eq + 1)};
        rb_ary_push(a, rb_ary_new_from_values(2, pr));
    }
    return a;
}
static VALUE env_to_h(VALUE self) {
    (void)self;
    VALUE h = rb_hash_new(), p = env_pairs();
    for (long i = 0; i < RARRAY_LEN(p); i++) rb_hash_aset(h, RARRAY_AREF(RARRAY_AREF(p, i), 0), RARRAY_AREF(RARRAY_AREF(p, i), 1));
    if (rb_block_given_p()) {
        VALUE r = rb_hash_new();
        for (long i = 0; i < RARRAY_LEN(p); i++) {
            VALUE kv = rb_yield_values(2, RARRAY_AREF(RARRAY_AREF(p, i), 0), RARRAY_AREF(RARRAY_AREF(p, i), 1));
            VALUE a = rb_check_array_type(kv);
            if (NIL_P(a) || RARRAY_LEN(a) != 2) rb_raise(rb_eTypeError, "wrong element type %s (expected array)", rb_obj_classname(kv));
            rb_hash_aset(r, RARRAY_AREF(a, 0), RARRAY_AREF(a, 1));
        }
        return r;
    }
    return h;
}
static VALUE env_col(int which) {
    VALUE p = env_pairs(), a = rb_ary_new();
    for (long i = 0; i < RARRAY_LEN(p); i++) rb_ary_push(a, RARRAY_AREF(RARRAY_AREF(p, i), which));
    return a;
}
static VALUE env_keys(VALUE self) { (void)self; return env_col(0); }
static VALUE env_values(VALUE self) { (void)self; return env_col(1); }
static VALUE env_size_fn(VALUE s, VALUE a, VALUE e) { (void)s; (void)a; (void)e; return LONG2NUM(RARRAY_LEN(env_pairs())); }
static VALUE env_each_pair(VALUE self) {
    if (!rb_block_given_p()) return rb_enumeratorize_with_size(self, ID2SYM(rb_intern("each_pair")), 0, NULL, env_size_fn);
    VALUE p = env_pairs();
    for (long i = 0; i < RARRAY_LEN(p); i++) rb_yield(RARRAY_AREF(p, i));
    return self;
}
static VALUE env_each_key(VALUE self) {
    if (!rb_block_given_p()) return rb_enumeratorize_with_size(self, ID2SYM(rb_intern("each_key")), 0, NULL, env_size_fn);
    VALUE k = env_col(0);
    for (long i = 0; i < RARRAY_LEN(k); i++) rb_yield(RARRAY_AREF(k, i));
    return self;
}
static VALUE env_each_value(VALUE self) {
    if (!rb_block_given_p()) return rb_enumeratorize_with_size(self, ID2SYM(rb_intern("each_value")), 0, NULL, env_size_fn);
    VALUE k = env_col(1);
    for (long i = 0; i < RARRAY_LEN(k); i++) rb_yield(RARRAY_AREF(k, i));
    return self;
}
VALUE rb_env_clear(void) {
    VALUE k = env_col(0);
    for (long i = 0; i < RARRAY_LEN(k); i++) ruby_setenv(RSTRING_PTR(RARRAY_AREF(k, i)), NULL);
    return envobj;
}
static VALUE env_clear_m(VALUE self) { (void)self; return rb_env_clear(); }
static VALUE env_size(VALUE self) { (void)self; return LONG2NUM(RARRAY_LEN(env_pairs())); }
static VALUE env_empty_p(VALUE self) { (void)self; return RB_BOOL(RARRAY_LEN(env_pairs()) == 0); }
static VALUE env_inspect(VALUE self) { return rb_inspect(env_to_h(self)); }
static VALUE env_to_s(VALUE self) { (void)self; return rb_usascii_str_new_cstr("ENV"); }
static VALUE env_to_a(VALUE self) { (void)self; return env_pairs(); }
static VALUE env_has_value(VALUE self, VALUE v) {
    (void)self;
    if (!STRING_P(v)) return Qfalse;
    VALUE vals = env_col(1);
    for (long i = 0; i < RARRAY_LEN(vals); i++) if (rb_str_equal(RARRAY_AREF(vals, i), v) == Qtrue) return Qtrue;
    return Qfalse;
}
static VALUE env_key(VALUE self, VALUE v) {
    (void)self;
    v = rb_string_value(&v);
    VALUE p = env_pairs();
    for (long i = 0; i < RARRAY_LEN(p); i++)
        if (rb_str_equal(RARRAY_AREF(RARRAY_AREF(p, i), 1), v) == Qtrue) return RARRAY_AREF(RARRAY_AREF(p, i), 0);
    return Qnil;
}
static VALUE env_assoc(VALUE self, VALUE k) {
    VALUE v = env_aref(self, k);
    if (NIL_P(v)) return Qnil;
    VALUE a[2] = {k, v};
    return rb_ary_new_from_values(2, a);
}
static VALUE env_values_at(int argc, const VALUE *argv, VALUE self) {
    VALUE a = rb_ary_new();
    for (int i = 0; i < argc; i++) rb_ary_push(a, env_aref(self, argv[i]));
    return a;
}
static VALUE env_update(VALUE self, VALUE h) {
    h = rb_convert_type(h, T_HASH, "Hash", "to_hash");
    VALUE keys = rb_funcall(h, rb13_id_keys, 0);
    for (long i = 0; i < RARRAY_LEN(keys); i++) {
        VALUE k = RARRAY_AREF(keys, i), v = rb_hash_aref(h, k);
        if (rb_block_given_p()) {
            VALUE old = env_aref(self, k);
            if (!NIL_P(old)) v = rb_yield_values(3, k, old, v);
        }
        env_aset(self, k, v);
    }
    return self;
}
static VALUE env_replace(VALUE self, VALUE h) {
    h = rb_convert_type(h, T_HASH, "Hash", "to_hash");
    VALUE keys = env_col(0);
    for (long i = 0; i < RARRAY_LEN(keys); i++)
        if (rb_hash_lookup2(h, RARRAY_AREF(keys, i), Qundef) == Qundef) ruby_setenv(RSTRING_PTR(RARRAY_AREF(keys, i)), NULL);
    return env_update(self, h);
}
static VALUE env_filter(VALUE self, int keep, int bang, const char *name) {
    if (!rb_block_given_p()) return rb_enumeratorize_with_size(self, ID2SYM(rb_intern(name)), 0, NULL, env_size_fn);
    VALUE p = env_pairs();
    VALUE out = rb_hash_new();
    long changed = 0;
    for (long i = 0; i < RARRAY_LEN(p); i++) {
        VALUE k = RARRAY_AREF(RARRAY_AREF(p, i), 0), v = RARRAY_AREF(RARRAY_AREF(p, i), 1);
        int t = RTEST(rb_yield_values(2, k, v));
        int stay = keep ? t : !t;
        if (bang) { if (!stay) { ruby_setenv(RSTRING_PTR(k), NULL); changed++; } }
        else if (stay) rb_hash_aset(out, k, v);
    }
    if (bang) return (changed || bang == 2) ? self : Qnil;
    return out;
}
static VALUE env_select(VALUE self) { return env_filter(self, 1, 0, "select"); }
static VALUE env_reject(VALUE self) { return env_filter(self, 0, 0, "reject"); }
static VALUE env_select_bang(VALUE self) { return env_filter(self, 1, 1, "select!"); }
static VALUE env_reject_bang(VALUE self) { return env_filter(self, 0, 1, "reject!"); }
static VALUE env_keep_if(VALUE self) { return env_filter(self, 1, 2, "keep_if"); }
static VALUE env_delete_if(VALUE self) { return env_filter(self, 0, 2, "delete_if"); }
static VALUE env_slice(int argc, const VALUE *argv, VALUE self) {
    VALUE h = rb_hash_new();
    for (int i = 0; i < argc; i++) {
        VALUE v = env_aref(self, argv[i]);
        if (!NIL_P(v)) rb_hash_aset(h, argv[i], v);
    }
    return h;
}
static VALUE env_shift(VALUE self) {
    (void)self;
    VALUE p = env_pairs();
    if (!RARRAY_LEN(p)) return Qnil;
    VALUE pr = RARRAY_AREF(p, 0);
    ruby_setenv(RSTRING_PTR(RARRAY_AREF(pr, 0)), NULL);
    return pr;
}
static VALUE env_invert(VALUE self) { return rb_funcall(env_to_h(self), rb_intern("invert"), 0); }
static VALUE env_rehash(VALUE self) { (void)self; return Qnil; }   /* o ENV lê o environ a cada acesso: não há cache */

/* ------------------------------------------------------------------ $SAFE e confiança (Ruby 2.6) */
void rb_check_trusted(VALUE obj) {
    /* no 2.6 a marca de "untrusted" virou sinônimo de taint e esta checagem não faz mais nada (rb_check_trusted_internal) */
    (void)obj;
}
void rb_error_untrusted(VALUE obj) {
    /* idem: mantida só pela ABI, como no 2.6 */
    (void)obj;
}
void rb_insecure_operation(void) {
    ID f = rb_frame_this_func();
    if (f) rb_raise(rb_eSecurityError, "Insecure operation - %s", rb_id2name(f));
    rb_raise(rb_eSecurityError, "Insecure operation: -r");
}
void rb_secure(int level) {
    if (level <= rb_safe_level()) {
        ID f = rb_frame_this_func();
        if (f) rb_raise(rb_eSecurityError, "Insecure operation `%s' at level %d", rb_id2name(f), rb_safe_level());
        rb_raise(rb_eSecurityError, "Insecure operation at level %d", rb_safe_level());
    }
}
void rb_secure_update(VALUE obj) {
    /* o 2.6 só verifica o objeto quando $SAFE >= 4, nível que não existe mais: sem efeito, como lá */
    (void)obj;
}
/* rb_path_check: recusa diretório gravável por todos sem o bit sticky em cada elemento do PATH dado */
int rb_path_check(const char *path) {
    if (!path) return 1;
    const char *p = path;
    while (*p) {
        const char *e = strchr(p, ':');
        long n = e ? e - p : (long)strlen(p);
        if (n > 0 && n < 1024) {
            char dir[1024];
            memcpy(dir, p, n);
            dir[n] = 0;
            /* sobe pelos pais, como o ruby */
            for (;;) {
                rb13_stat_t st;
                if (stat(dir, &st) == 0 && (st.st_mode & 0002) && !(st.st_mode & 01000)) {
                    rb_warn("Insecure world writable dir %s in PATH, mode 0%o", dir, (unsigned)(st.st_mode & 07777));
                    return 0;
                }
                char *s = strrchr(dir, '/');
                if (!s || s == dir) break;
                *s = 0;
            }
        }
        if (!e) break;
        p = e + 1;
    }
    return 1;
}
int rb_env_path_tainted(void) {
    const char *p = getenv("PATH");
    return p ? !rb_path_check(p) : 0;
}

/* ------------------------------------------------------------------ Float#rationalize */
static VALUE fsub(VALUE a, VALUE b) { return rb_funcall(a, rb_intern("-"), 1, b); }
static VALUE fadd(VALUE a, VALUE b) { return rb_funcall(a, rb_intern("+"), 1, b); }
static VALUE fmul(VALUE a, VALUE b) { return rb_funcall(a, rb_intern("*"), 1, b); }
static int flt(VALUE a, VALUE b) { return RTEST(rb_funcall(a, rb_intern("<"), 1, b)); }
static VALUE frecip(VALUE a) { return rb_funcall(rb_rational_new(INT2FIX(1), INT2FIX(1)), rb_intern("/"), 1, a); }
/* o racional de menor denominador em [a, b] (frações contínuas); a <= b, ambos positivos */
static void simplest_between(VALUE a, VALUE b, VALUE *p, VALUE *q) {
    VALUE p0 = INT2FIX(0), p1 = INT2FIX(1), q0 = INT2FIX(1), q1 = INT2FIX(0);
    VALUE c;
    for (;;) {
        c = rb_funcall(a, rb_intern("ceil"), 0);
        if (flt(c, b)) break;
        VALUE k = fsub(c, INT2FIX(1));
        VALUE p2 = fadd(fmul(k, p1), p0), q2 = fadd(fmul(k, q1), q0);
        VALUE t = frecip(fsub(b, k));
        b = frecip(fsub(a, k));
        a = t;
        p0 = p1; q0 = q1; p1 = p2; q1 = q2;
    }
    *p = fadd(fmul(c, p1), p0);
    *q = fadd(fmul(c, q1), q0);
}
static VALUE rationalize_range(VALUE a, VALUE b) {
    int neg = 0;
    if (flt(b, INT2FIX(0))) { VALUE t = rb_funcall(a, rb_intern("-@"), 0); a = rb_funcall(b, rb_intern("-@"), 0); b = t; neg = 1; }
    if (flt(a, INT2FIX(0))) return rb_rational_new(INT2FIX(0), INT2FIX(1));   /* o intervalo contém o zero */
    VALUE p, q;
    simplest_between(a, b, &p, &q);
    if (neg) p = rb_funcall(p, rb_intern("-@"), 0);
    return rb_rational_new(p, q);
}
VALUE rb_flt_rationalize_with_prec(VALUE flt_v, VALUE prec) {
    VALUE e = rb_funcall(prec, rb_intern("abs"), 0);
    VALUE a = fsub(flt_v, e), b = fadd(flt_v, e);
    if (RTEST(rb_equal(a, b))) return rb_funcall(flt_v, rb_intern("to_r"), 0);
    return rationalize_range(a, b);
}
VALUE rb_flt_rationalize(VALUE flt_v) {
    double d = rb_float_value(flt_v);
    int neg = d < 0;
    if (neg) d = -d;
    union { double d; uint64_t u; } x = {d};
    int ex = (int)((x.u >> 52) & 0x7ff);
    uint64_t m = x.u & ((1ULL << 52) - 1);
    int n;
    if (ex) { m |= 1ULL << 52; n = ex - 1075; }
    else n = -1074;
    VALUE r;
    if (m == 0 || n >= 0) {
        VALUE f = rb_funcall(LONG2NUM((long)m), rb_intern("<<"), 1, INT2FIX(n > 0 ? n : 0));
        r = rb_rational_new(f, INT2FIX(1));
    } else {
        /* a mantissa inteira m·2^n: o intervalo é (2m-1, 2m+1) / 2^(1-n) */
        VALUE den = rb_funcall(INT2FIX(1), rb_intern("<<"), 1, INT2FIX(1 - n));
        VALUE twom = fmul(LONG2NUM((long)m), INT2FIX(2));
        VALUE a = rb_rational_new(fsub(twom, INT2FIX(1)), den), b = rb_rational_new(fadd(twom, INT2FIX(1)), den);
        r = rationalize_range(a, b);
    }
    if (neg) r = rb_funcall(r, rb_intern("-@"), 0);
    return r;
}

/* Range no Marshal: um Object com excl, begin e end (o range_dumper/range_loader do range.c) */
static ID id_excl, id_begin, id_end;
static VALUE range_dumper(VALUE range) {
    VALUE b, e;
    int excl;
    rb_range_values(range, &b, &e, &excl);
    VALUE v = rb_obj_alloc(rb_cObject);
    rb_ivar_set(v, id_excl, RB_BOOL(excl));
    rb_ivar_set(v, id_begin, b);
    rb_ivar_set(v, id_end, e);
    return v;
}
static VALUE range_loader(VALUE range, VALUE obj) {
    if (SPECIAL_CONST_P(obj) || BUILTIN_TYPE(obj) != T_OBJECT || RBASIC(obj)->klass != rb_cObject)
        rb_raise(rb_eTypeError, "not a dumped range object");
    if (SPECIAL_CONST_P(range) || BUILTIN_TYPE(range) != T_STRUCT || RSTRUCT(range)->len < 3)
        rb_raise(rb_eTypeError, "not a range");
    VALUE b = rb_ivar_get(obj, id_begin), e = rb_ivar_get(obj, id_end);
    if (!(FIXNUM_P(b) && FIXNUM_P(e)) && !NIL_P(b) && !NIL_P(e) && NIL_P(rb_funcall(b, rb_intern("<=>"), 1, e)))
        rb_raise(rb_eArgError, "bad value for range");
    RSTRUCT(range)->ptr[0] = b;
    RSTRUCT(range)->ptr[1] = e;
    RSTRUCT(range)->ptr[2] = RB_BOOL(RTEST(rb_ivar_get(obj, id_excl)));
    return range;
}
static VALUE flo_rationalize_m(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 0, 1);
    return argc ? rb_flt_rationalize_with_prec(self, argv[0]) : rb_flt_rationalize(self);
}
static VALUE int_rationalize_m(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 0, 1);
    return rb_rational_new(self, INT2FIX(1));
}
static VALUE rat_rationalize_m(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 0, 1);
    if (!argc) return self;
    VALUE e = rb_funcall(argv[0], rb_intern("abs"), 0);
    VALUE a = fsub(self, e), b = fadd(self, e);
    if (RTEST(rb_equal(a, b))) return self;
    return rationalize_range(a, b);
}

/* ------------------------------------------------------------------ diversos da API C */
void rb_out_of_int(long num) {
    rb_raise(rb_eRangeError, "integer %ld too %s to convert to `int'", num, num < 0 ? "small" : "big");
}
VALUE rb_singleton_class_clone(VALUE obj) {
    VALUE klass = RBASIC(obj)->klass;
    if (!(RBASIC(klass)->flags & FL_SINGLETON)) return klass;
    VALUE clone = rb13_class_boot(RCLASS_SUPER_RAW(klass), T_CLASS);
    RBASIC(clone)->flags |= FL_SINGLETON;
    VALUE mk = RBASIC(klass)->klass;
    if (TYPE_P(obj, T_CLASS) || TYPE_P(obj, T_MODULE)) RBASIC(clone)->klass = mk == klass ? clone : rb_singleton_class_clone(klass);
    else RBASIC(clone)->klass = mk;
    rclass_ext *x = RCLASS_EXT(klass), *y = RCLASS_EXT(clone);
    if (x->iv_tbl) y->iv_tbl = st_copy(x->iv_tbl);
    if (x->const_tbl) y->const_tbl = st_copy(x->const_tbl);
    if (x->m_tbl) {
        y->m_tbl = st_init_numtable();
        st_index_t i = 0;
        st_data_t k, v;
        while (rb13_st_next(x->m_tbl, &i, &k, &v)) {
            rb_me_t *me = malloc(sizeof *me);
            *me = *(rb_me_t *)v;
            if (me->owner == klass) me->owner = clone;
            st_insert(y->m_tbl, k, (st_data_t)me);
        }
    }
    y->allocator = x->allocator;
    rb_clear_method_cache_by_class(clone);
    return clone;
}
void explicit_bzero(void *b, size_t len) { if (len) memset_s(b, len, 0, len); }
static char proctitle[256];
void setproctitle(const char *fmt, ...) {
    /* o macOS não tem título de processo: guarda o texto como nome do programa (getprogname) */
    if (!fmt) { proctitle[0] = 0; setprogname(origargv && origargv[0] ? origargv[0] : "ruby"); return; }
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(proctitle, sizeof proctitle, fmt, ap);
    va_end(ap);
    setprogname(proctitle);
}
/* ordenação estável (merge sort) com o contexto do chamador, como o ruby_qsort (mm.c) */
typedef int (rb13_cmp_t)(const void *, const void *, void *);
static void msort(char *base, char *tmp, size_t n, size_t sz, rb13_cmp_t *cmp, void *d) {
    if (n < 2) return;
    if (n <= 8) {
        for (size_t i = 1; i < n; i++)
            for (size_t j = i; j > 0 && cmp(base + (j - 1) * sz, base + j * sz, d) > 0; j--) {
                memcpy(tmp, base + j * sz, sz);
                memcpy(base + j * sz, base + (j - 1) * sz, sz);
                memcpy(base + (j - 1) * sz, tmp, sz);
            }
        return;
    }
    size_t h = n / 2;
    msort(base, tmp, h, sz, cmp, d);
    msort(base + h * sz, tmp, n - h, sz, cmp, d);
    if (cmp(base + (h - 1) * sz, base + h * sz, d) <= 0) return;
    size_t i = 0, j = h, k = 0;
    while (i < h && j < n) {
        if (cmp(base + j * sz, base + i * sz, d) < 0) memcpy(tmp + k++ * sz, base + j++ * sz, sz);
        else memcpy(tmp + k++ * sz, base + i++ * sz, sz);
    }
    while (i < h) memcpy(tmp + k++ * sz, base + i++ * sz, sz);
    while (j < n) memcpy(tmp + k++ * sz, base + j++ * sz, sz);
    memcpy(base, tmp, n * sz);
}
void ruby_qsort(void *base, const size_t nel, const size_t size, rb13_cmp_t *cmp, void *d) {
    if (nel < 2 || !size) return;
    char *tmp = ruby_xmalloc2(nel, size);
    msort(base, tmp, nel, size, cmp, d);
    ruby_xfree(tmp);
}
/* palavras separadas por espaço ou vírgula (as opções de RUBYOPT e de --enable/--disable) */
void ruby_each_words(const char *str, void (*func)(const char *, int, void *), void *arg) {
    if (!str) return;
    const char *p = str;
    for (;;) {
        while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' || *p == '\f' || *p == '\v' || *p == ',') p++;
        if (!*p) break;
        const char *s = p;
        while (*p && *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r' && *p != '\f' && *p != '\v' && *p != ',') p++;
        long n = p - s;
        if (n > 255) n = 255;
        char buf[256];
        memcpy(buf, s, n);
        buf[n] = 0;
        func(buf, (int)n, arg);
    }
}
/* último componente do caminho; baselen sem as barras do fim, alllen com elas */
const char *ruby_enc_find_basename(const char *name, long *baselen, long *alllen, rb_encoding *enc) {
    (void)enc;
    long n = (long)strlen(name);
    const char *e = name + n;
    while (e > name + 1 && e[-1] == '/') e--;
    const char *p = e;
    while (p > name && p[-1] != '/') p--;
    if (p == e && e > name) p = e - 1;   /* só barras: a raiz */
    if (baselen) *baselen = e - p;
    if (alllen) *alllen = (name + n) - p;
    return p;
}
/* a extensão do último componente (do último '.', que não pode ser o primeiro caractere) */
const char *ruby_enc_find_extname(const char *name, long *len, rb_encoding *enc) {
    long bl;
    const char *b = ruby_enc_find_basename(name, &bl, NULL, enc);
    const char *dot = NULL;
    for (long i = 1; i < bl; i++) if (b[i] == '.') dot = b + i;
    if (!dot || dot == b + bl - 1) {
        if (len) *len = 0;
        return dot && dot == b + bl - 1 ? dot : NULL;
    }
    if (len) *len = (b + bl) - dot;
    return dot;
}

/* ------------------------------------------------------------------ ARGV e $0 */
VALUE rb13_argv_ary(void) {
    if (!argv_ary) {
        argv_ary = rb_ary_new();
        rb_gc_register_address(&argv_ary);
    }
    return argv_ary;
}
VALUE rb_get_argv(void) { return rb13_argv_ary(); }
static void set_arg0(VALUE val, ID id, void *data, void *g) {
    (void)id; (void)data; (void)g;
    val = rb_string_value(&val);
    rb_argv0 = rb_str_new_frozen(val);
    setprogname(RSTRING_PTR(rb13_str_cstr(rb_argv0)));
}
void ruby_set_script_name(VALUE name) {
    script_name = rb_str_new_frozen(rb_String(name));
    rb_argv0 = script_name;
}
void ruby_script(const char *name) {
    if (name) ruby_set_script_name(rb_str_new_cstr(name));
}
void ruby_set_argv(int argc, char **argv) {
    VALUE a = rb13_argv_ary();
    rb_ary_clear(a);
    for (int i = 0; i < argc; i++) {
        VALUE s = rb_str_new_cstr(argv[i]);
        rb_obj_freeze(s);
        rb_ary_push(a, s);
    }
}
void ruby_sysinit(int *argc, char ***argv) {
    if (argc) origargc = *argc;
    if (argv) origargv = *argv;
}
void ruby_incpush(const char *path) {
    if (!path) return;
    rb13_ensure_init();
    const char *p = path;
    while (*p) {
        const char *e = strchr(p, ':');
        long n = e ? e - p : (long)strlen(p);
        if (n) rb_ary_push(rb13_load_path, rb_str_freeze(rb_str_new(p, n)));
        if (!e) break;
        p = e + 1;
    }
}
void ruby_init_loadpath(void) {
    rb13_ensure_init();
    /* a ordem do $LOAD_PATH do ruby do sistema no macOS */
    static const char *dirs[] = {
        "/Library/Ruby/Site/2.6.0", "/Library/Ruby/Site/2.6.0/" RB13_PLATFORM, "/Library/Ruby/Site",
        "/System/Library/Frameworks/Ruby.framework/Versions/2.6/usr/lib/ruby/vendor_ruby/2.6.0",
        "/System/Library/Frameworks/Ruby.framework/Versions/2.6/usr/lib/ruby/vendor_ruby/2.6.0/" RB13_PLATFORM,
        "/System/Library/Frameworks/Ruby.framework/Versions/2.6/usr/lib/ruby/vendor_ruby",
        "/System/Library/Frameworks/Ruby.framework/Versions/2.6/usr/lib/ruby/2.6.0",
        "/System/Library/Frameworks/Ruby.framework/Versions/2.6/usr/lib/ruby/2.6.0/" RB13_PLATFORM, NULL};
    for (int i = 0; dirs[i]; i++) {
        VALUE d = rb_str_freeze(rb_str_new_cstr(dirs[i]));
        int dup = 0;
        for (long k = 0; k < RARRAY_LEN(rb13_load_path); k++) if (rb_str_equal(RARRAY_AREF(rb13_load_path, k), d) == Qtrue) dup = 1;
        if (!dup) rb_ary_push(rb13_load_path, d);
    }
    const char *rlib = getenv("RUBYLIB");
    if (rlib) {
        /* RUBYLIB vem antes dos diretórios padrão */
        VALUE save = rb_ary_dup(rb13_load_path);
        rb_ary_clear(rb13_load_path);
        ruby_incpush(rlib);
        for (long k = 0; k < RARRAY_LEN(save); k++) rb_ary_push(rb13_load_path, RARRAY_AREF(save, k));
    }
}
static int prog_inited;
void ruby_prog_init(void) {
    if (prog_inited) return;
    prog_inited = 1;
    rb_define_hooked_variable("$0", &rb_argv0, NULL, (void (*)())set_arg0);
    rb_define_hooked_variable("$PROGRAM_NAME", &rb_argv0, NULL, (void (*)())set_arg0);
    rb_define_global_const("ARGV", rb13_argv_ary());
}
void ruby_show_version(void) {
    rb13_io_write_fd(1, ruby_description, (long)strlen(ruby_description));
    rb13_io_write_fd(1, "\n", 1);
}
void ruby_show_copyright(void) {
    rb13_io_write_fd(1, ruby_copyright, (long)strlen(ruby_copyright));
    rb13_io_write_fd(1, "\n", 1);
    exit(0);
}

/* ------------------------------------------------------------------ ciclo de vida */
static int misc_inited, vm_inited, in_cleanup;
typedef void ruby_vm_at_exit_func(void *vm);
static ruby_vm_at_exit_func *vm_exit_funcs[32];
static int nvm_exit_funcs;
void ruby_vm_at_exit(ruby_vm_at_exit_func *func) {
    if (nvm_exit_funcs < 32) vm_exit_funcs[nvm_exit_funcs++] = func;
    else rb_raise(rb_eRuntimeError, "too many ruby_vm_at_exit functions");
}
int ruby_vm_destruct(void *vm) {
    for (int i = nvm_exit_funcs - 1; i >= 0; i--) vm_exit_funcs[i](vm);
    nvm_exit_funcs = 0;
    return 0;
}
static void *stack_top_guess(void) {
    char *here = __builtin_frame_address(0);
    void *pend = rb13_gc_pending_stack_base();
    if (pend && (char *)pend > here) return pend;
    char *top = pthread_get_stackaddr_np(pthread_self());
    /* o topo da pilha do pthread cobre os quadros do main do embutidor; só se for plausível (até 8 MiB acima) */
    if (top > here && top - here < (8L << 20)) return top - 64;
    return here + 4096 < top ? here + 4096 : here;
}
static void init_classes(void) {
    rb13_init_core();
    rb13_init_numeric();
    rb13_init_encoding();
    rb13_init_string();
    rb13_init_array();
    rb13_init_hash();
    rb13_init_range_struct();
    rb13_init_enum();
    rb13_init_regexp();
    rb13_init_eval();
    rb13_init_io();
    rb13_init_time_proc();
    rb13_init_thread();
    rb13_init_misc();
    rb13_vm_set_ready(1);
}
static void init_all(void) {
    rb13_vm_boot(stack_top_guess());
    init_classes();
}
void rb13_ensure_init(void) {
    if (vm_inited) return;
    vm_inited = 1;
    init_all();
}
int ruby_setup(void) {
    if (vm_inited) return 0;
    vm_inited = 1;
    rb13_vm_boot(stack_top_guess());
    /* a VM já tem a thread principal: uma exceção na carga das classes volta como estado, como no ruby_setup */
    int st;
    rb13_tag_t tag;
    RB13_PUSH_TAG(tag);
    st = RB13_EXEC_TAG(tag);
    if (st == 0) init_classes();
    RB13_POP_TAG(tag);
    return st;
}
void ruby_init(void) {
    int st = ruby_setup();
    if (st) {
        rb13_error_print(rb13_th ? rb13_th->errinfo : Qnil);
        exit(1);
    }
}
static VALUE end_body(VALUE a) { (void)a; rb_exec_end_proc(); return Qnil; }
static VALUE trap_body(VALUE a) { (void)a; rb_trap_exit(); return Qnil; }
static int exit_status_of(VALUE err, int ex) {
    if (NIL_P(err) || !err) return ex;
    if (RTEST(rb_obj_is_kind_of(err, rb_eSystemExit))) {
        VALUE st = rb_attr_get(err, rb_intern("status"));
        if (NIL_P(st)) st = rb_funcall(err, rb_intern("status"), 0);
        return FIXNUM_P(st) ? (int)FIX2LONG(st) : 1;
    }
    if (RTEST(rb_obj_is_kind_of(err, rb_eSignal)) && !RTEST(rb_obj_is_kind_of(err, rb_eInterrupt))) return 1;
    return 1;
}
static void kill_other_threads(void) {
    for (rb13_thread_t *t = rb13_threads; t; t = t->next) {
        if (t == rb13_main_th || t->parent || t->status == 2 || !t->self || NIL_P(t->self)) continue;
        rb_thread_kill(t->self);
    }
}
void ruby_finalize(void) {
    if (!rb13_th) return;
    int st = 0;
    rb_protect(trap_body, Qnil, &st);
    rb_protect(end_body, Qnil, &st);
    rb_gc_call_finalizer_at_exit();
    rb13_io_flush_all();
    ruby_sig_finalize();
}
int ruby_cleanup(volatile int ex) {
    if (!rb13_th) return ex;
    if (in_cleanup) return ex;
    in_cleanup = 1;
    VALUE err = rb13_th->errinfo;
    int state = 0;
    /* ex é o estado do salto (TAG_RAISE = 6 etc.) quando vem do ruby_exec_node */
    int status = ex == 0 ? 0 : exit_status_of(err, ex == TAG_RAISE || ex == TAG_FATAL ? 1 : ex);
    if (ex && !NIL_P(err) && err && !RTEST(rb_obj_is_kind_of(err, rb_eSystemExit))) {
        rb13_error_print(err);
        status = 1;
    }
    rb13_th->errinfo = Qnil;
    rb_protect(trap_body, Qnil, &state);
    rb_protect(end_body, Qnil, &state);
    if (state) {
        VALUE e2 = rb13_th->errinfo;
        if (RTEST(rb_obj_is_kind_of(e2, rb_eSystemExit))) status = exit_status_of(e2, 1);
        else if (!NIL_P(e2)) { rb13_error_print(e2); status = 1; }
    }
    kill_other_threads();
    rb_gc_call_finalizer_at_exit();
    rb13_io_flush_all();
    ruby_sig_finalize();
    ruby_vm_destruct(NULL);
    in_cleanup = 0;
    return status;
}
void ruby_stop(int ex) { exit(ruby_cleanup(ex)); }

/* opções da linha de comando: -e, -I, -r, -w/-W, -v/--version, --copyright, -C, -c (só sintaxe), --, script */
typedef struct { int argc; char **argv; } optarg_t;
static VALUE process_options_body(VALUE a) {
    optarg_t *o = (optarg_t *)a;
    rb13_ensure_init();
    ruby_prog_init();
    VALUE e_src = Qnil, requires = rb_ary_new();
    int i = 1, check_only = 0;
    const char *script = NULL;
    for (; i < o->argc; i++) {
        char *s = o->argv[i];
        if (s[0] != '-' || !s[1]) break;
        if (!strcmp(s, "--")) { i++; break; }
        if (!strcmp(s, "--version")) { ruby_show_version(); return Qtrue; }
        if (!strcmp(s, "--copyright")) ruby_show_copyright();
        if (!strcmp(s, "--disable-gems") || !strcmp(s, "--disable=gems") || !strncmp(s, "--enable", 8) || !strncmp(s, "--disable", 9)) continue;
        if (!strcmp(s, "-v")) { ruby_show_version(); rb_gv_set("$VERBOSE", Qtrue); if (i + 1 >= o->argc) return Qtrue; continue; }
        if (!strcmp(s, "-w") || !strcmp(s, "-W") || !strcmp(s, "-W2")) { rb_gv_set("$VERBOSE", Qtrue); continue; }
        if (!strcmp(s, "-W0")) { rb_gv_set("$VERBOSE", Qnil); continue; }
        if (!strcmp(s, "-W1")) { rb_gv_set("$VERBOSE", Qfalse); continue; }
        if (!strcmp(s, "-d") || !strcmp(s, "--debug")) { rb_gv_set("$DEBUG", Qtrue); rb_gv_set("$VERBOSE", Qtrue); continue; }
        if (!strcmp(s, "-c")) { check_only = 1; continue; }
        if (s[1] == 'e') {
            const char *src = s[2] ? s + 2 : (i + 1 < o->argc ? o->argv[++i] : NULL);
            if (!src) rb_raise(rb_eRuntimeError, "no code specified for -e");
            if (NIL_P(e_src)) e_src = rb_str_new(0, 0);
            else rb_str_cat(e_src, "\n", 1);
            rb_str_cat_cstr(e_src, src);
            continue;
        }
        if (s[1] == 'I') {
            const char *d = s[2] ? s + 2 : (i + 1 < o->argc ? o->argv[++i] : NULL);
            if (d) ruby_incpush(d);
            continue;
        }
        if (s[1] == 'r') {
            const char *f = s[2] ? s + 2 : (i + 1 < o->argc ? o->argv[++i] : NULL);
            if (f) rb_ary_push(requires, rb_str_new_cstr(f));
            continue;
        }
        if (s[1] == 'C') {
            const char *d = s[2] ? s + 2 : (i + 1 < o->argc ? o->argv[++i] : NULL);
            if (d && chdir(d) != 0) rb_sys_fail(d);
            continue;
        }
        rb_raise(rb_eRuntimeError, "invalid option %s  (-h will show valid options)", s);
    }
    ruby_init_loadpath();
    VALUE src;
    const char *fname;
    if (!NIL_P(e_src)) {
        src = e_src;
        fname = "-e";
        ruby_script("-e");
    } else {
        script = i < o->argc ? o->argv[i++] : "-";
        fname = script;
        ruby_script(script);
        if (!strcmp(script, "-")) {
            src = rb_funcall(rb_stdin, rb_intern("read"), 0);
            if (NIL_P(src)) src = rb_str_new(0, 0);
        } else {
            int fd = open(script, 0);
            if (fd < 0) {
                rb_raise(rb_eLoadError, "cannot load such file -- %s", script);
            }
            src = rb_str_new(0, 0);
            char buf[8192];
            long n;
            while ((n = read(fd, buf, sizeof buf)) > 0) rb_str_cat(src, buf, n);
            close(fd);
        }
    }
    ruby_set_argv(o->argc - i, o->argv + i);
    for (long k = 0; k < RARRAY_LEN(requires); k++) rb_require(RSTRING_PTR(RARRAY_AREF(requires, k)));
    void *node = rb13_parse_string_node(src, fname);
    if (!node) rb_exc_raise(rb13_th->errinfo);
    if (check_only) {
        const char *ok = "Syntax OK\n";
        rb13_io_write_fd(1, ok, (long)strlen(ok));
        return Qtrue;
    }
    VALUE wrap = rb_data_object_wrap(0, node, NULL, NULL);
    return wrap;
}
static void *node_of(VALUE v) {
    if (SPECIAL_CONST_P(v)) return (void *)v;
    return DATA_PTR(v);
}
void *ruby_process_options(int argc, char **argv) {
    rb13_ensure_init();
    optarg_t o = {argc, argv};
    VALUE r = process_options_body((VALUE)&o);
    return node_of(r);
}
void *ruby_options(int argc, char **argv) {
    rb13_ensure_init();
    optarg_t o = {argc, argv};
    int st = 0;
    VALUE r = rb_protect(process_options_body, (VALUE)&o, &st);
    if (st) {
        VALUE err = rb13_th->errinfo;
        if (RTEST(rb_obj_is_kind_of(err, rb_eSystemExit))) {
            int s = exit_status_of(err, 1);
            rb13_th->errinfo = Qnil;
            return (void *)(VALUE)(s == 0 ? Qtrue : Qfalse);
        }
        rb13_error_print(err);
        rb13_th->errinfo = Qnil;
        return (void *)(VALUE)INT2FIX(st);
    }
    return node_of(r);
}
int ruby_executable_node(void *n, int *status) {
    VALUE v = (VALUE)n;
    int s;
    if (v == Qtrue) s = 0;
    else if (v == Qfalse) s = 1;
    else if (FIXNUM_P(v)) s = (int)FIX2LONG(v);
    else if (!n) s = 1;
    else return 1;
    if (status) *status = s;
    return 0;
}
static VALUE exec_body(VALUE a) { return rb13_run_parsed((void *)a); }
int ruby_exec_node(void *n) {
    int st;
    if (!ruby_executable_node(n, &st)) return 0;
    st = 0;
    rb_protect(exec_body, (VALUE)n, &st);
    return st;
}
int ruby_run_node(void *n) {
    int status;
    if (!ruby_executable_node(n, &status)) {
        ruby_cleanup(0);
        return status;
    }
    return ruby_cleanup(ruby_exec_node(n));
}

/* ------------------------------------------------------------------ inicialização */
static VALUE gc_s_new_err(VALUE k) { rb_raise(rb_eNoMethodError, "undefined method `new' for %s:Module", rb_class2name(k)); }
void rb13_init_misc(void) {
    if (misc_inited) return;
    misc_inited = 1;
    id_hash_iv = rb_intern("@hash");
    rb_gc_register_address(&script_name);
    rb_gc_register_address(&rb_argv0);
    rb_argv0 = rb_str_new_cstr("ruby");
    script_name = Qnil;

    rb_mGC = rb_define_module("GC");
    rb_define_module_function(rb_mGC, "start", (VALUE(*)())gc_start_m, -1);
    rb_define_module_function(rb_mGC, "enable", (VALUE(*)())gc_enable_m, 0);
    rb_define_module_function(rb_mGC, "disable", (VALUE(*)())gc_disable_m, 0);
    rb_define_module_function(rb_mGC, "count", (VALUE(*)())gc_count_m, 0);
    rb_define_module_function(rb_mGC, "stat", (VALUE(*)())gc_stat_m, -1);
    rb_define_module_function(rb_mGC, "latest_gc_info", (VALUE(*)())gc_latest_m, -1);
    rb_define_module_function(rb_mGC, "stress", (VALUE(*)())gc_stress_get, 0);
    rb_define_module_function(rb_mGC, "stress=", (VALUE(*)())gc_stress_set, 1);
    rb_define_module_function(rb_mGC, "compact", (VALUE(*)())gc_compact_like, 0);
    rb_define_method(rb_mGC, "garbage_collect", (VALUE(*)())gc_start_m, -1);
    rb_define_const(rb_mGC, "INTERNAL_CONSTANTS", rb_hash_new());
    rb_define_const(rb_mGC, "OPTS", rb_ary_new());
    (void)gc_s_new_err;

    mObjectSpace = rb_define_module("ObjectSpace");
    rb_define_module_function(mObjectSpace, "each_object", (VALUE(*)())os_each_object, -1);
    rb_define_module_function(mObjectSpace, "garbage_collect", (VALUE(*)())os_garbage_collect, -1);
    rb_define_module_function(mObjectSpace, "define_finalizer", (VALUE(*)())os_define_finalizer, -1);
    rb_define_module_function(mObjectSpace, "undefine_finalizer", (VALUE(*)())os_undefine_finalizer, 1);
    rb_define_module_function(mObjectSpace, "count_objects", (VALUE(*)())os_count_objects, -1);
    rb_define_module_function(mObjectSpace, "_id2ref", (VALUE(*)())os_id2ref, 1);

    cSet = rb_define_class("Set", rb_cObject);
    rb_include_module(cSet, rb_mEnumerable);
    rb_define_singleton_method(cSet, "[]", (VALUE(*)())set_s_create, -1);
    rb_define_method(cSet, "initialize", (VALUE(*)())set_initialize, -1);
    rb_define_method(cSet, "initialize_copy", (VALUE(*)())set_init_copy, 1);
    rb_define_method(cSet, "freeze", (VALUE(*)())set_freeze, 0);
    rb_define_method(cSet, "size", (VALUE(*)())set_size, 0);
    rb_define_method(cSet, "length", (VALUE(*)())set_size, 0);
    rb_define_method(cSet, "empty?", (VALUE(*)())set_empty_p, 0);
    rb_define_method(cSet, "clear", (VALUE(*)())set_clear, 0);
    rb_define_method(cSet, "replace", (VALUE(*)())set_replace, 1);
    rb_define_method(cSet, "to_set", (VALUE(*)())set_to_set, -1);
    rb_define_method(cSet, "flatten", (VALUE(*)())set_flatten, 0);
    rb_define_method(cSet, "flatten!", (VALUE(*)())set_flatten_bang, 0);
    rb_define_method(cSet, "include?", (VALUE(*)())set_include_p, 1);
    rb_define_method(cSet, "member?", (VALUE(*)())set_include_p, 1);
    rb_define_method(cSet, "===", (VALUE(*)())set_include_p, 1);
    rb_define_method(cSet, "superset?", (VALUE(*)())set_superset_p, 1);
    rb_define_method(cSet, ">=", (VALUE(*)())set_superset_p, 1);
    rb_define_method(cSet, "proper_superset?", (VALUE(*)())set_psuperset_p, 1);
    rb_define_method(cSet, ">", (VALUE(*)())set_psuperset_p, 1);
    rb_define_method(cSet, "subset?", (VALUE(*)())set_subset_p, 1);
    rb_define_method(cSet, "<=", (VALUE(*)())set_subset_p, 1);
    rb_define_method(cSet, "proper_subset?", (VALUE(*)())set_psubset_p, 1);
    rb_define_method(cSet, "<", (VALUE(*)())set_psubset_p, 1);
    rb_define_method(cSet, "<=>", (VALUE(*)())set_cmp, 1);
    rb_define_method(cSet, "intersect?", (VALUE(*)())set_intersect_p, 1);
    rb_define_method(cSet, "disjoint?", (VALUE(*)())set_disjoint_p, 1);
    rb_define_method(cSet, "each", (VALUE(*)())set_each, 0);
    rb_define_method(cSet, "add", (VALUE(*)())set_add, 1);
    rb_define_method(cSet, "<<", (VALUE(*)())set_add, 1);
    rb_define_method(cSet, "add?", (VALUE(*)())set_add_p, 1);
    rb_define_method(cSet, "delete", (VALUE(*)())set_delete, 1);
    rb_define_method(cSet, "delete?", (VALUE(*)())set_delete_p, 1);
    rb_define_method(cSet, "delete_if", (VALUE(*)())set_delete_if, 0);
    rb_define_method(cSet, "keep_if", (VALUE(*)())set_keep_if, 0);
    rb_define_method(cSet, "collect!", (VALUE(*)())set_map_bang, 0);
    rb_define_method(cSet, "map!", (VALUE(*)())set_map_bang, 0);
    rb_define_method(cSet, "reject!", (VALUE(*)())set_reject_bang, 0);
    rb_define_method(cSet, "select!", (VALUE(*)())set_select_bang, 0);
    rb_define_method(cSet, "filter!", (VALUE(*)())set_select_bang, 0);
    rb_define_method(cSet, "merge", (VALUE(*)())set_merge, 1);
    rb_define_method(cSet, "subtract", (VALUE(*)())set_subtract, 1);
    rb_define_method(cSet, "|", (VALUE(*)())set_union, 1);
    rb_define_method(cSet, "+", (VALUE(*)())set_union, 1);
    rb_define_method(cSet, "union", (VALUE(*)())set_union, 1);
    rb_define_method(cSet, "-", (VALUE(*)())set_difference, 1);
    rb_define_method(cSet, "difference", (VALUE(*)())set_difference, 1);
    rb_define_method(cSet, "&", (VALUE(*)())set_intersection, 1);
    rb_define_method(cSet, "intersection", (VALUE(*)())set_intersection, 1);
    rb_define_method(cSet, "^", (VALUE(*)())set_xor, 1);
    rb_define_method(cSet, "==", (VALUE(*)())set_eq, 1);
    rb_define_method(cSet, "hash", (VALUE(*)())set_hash_m, 0);
    rb_define_method(cSet, "eql?", (VALUE(*)())set_eql, 1);
    rb_define_method(cSet, "reset", (VALUE(*)())set_reset, 0);
    rb_define_method(cSet, "classify", (VALUE(*)())set_classify, 0);
    rb_define_method(cSet, "to_a", (VALUE(*)())set_to_a, 0);
    rb_define_method(cSet, "inspect", (VALUE(*)())set_inspect, 0);
    rb_define_method(cSet, "to_s", (VALUE(*)())set_inspect, 0);
    rb_define_method(cSet, "compare_by_identity", (VALUE(*)())set_compare_by_identity, 0);
    rb_define_method(cSet, "compare_by_identity?", (VALUE(*)())set_compare_by_identity_p, 0);
    rb_define_method(rb_mEnumerable, "to_set", (VALUE(*)())enum_to_set, -1);

    VALUE cBacktrace = rb_define_class_under(rb_cThread, "Backtrace", rb_cObject);
    rb_undef_alloc_func(cBacktrace);
    cLocation = rb_define_class_under(cBacktrace, "Location", rb_cObject);
    rb_undef_alloc_func(cLocation);
    rb_undef_method(rb_singleton_class(cLocation), "new");
    rb_define_method(cLocation, "path", (VALUE(*)())loc_path, 0);
    rb_define_method(cLocation, "lineno", (VALUE(*)())loc_lineno, 0);
    rb_define_method(cLocation, "label", (VALUE(*)())loc_label, 0);
    rb_define_method(cLocation, "base_label", (VALUE(*)())loc_base_label, 0);
    rb_define_method(cLocation, "absolute_path", (VALUE(*)())loc_absolute_path, 0);
    rb_define_method(cLocation, "to_s", (VALUE(*)())loc_to_s, 0);
    rb_define_method(cLocation, "inspect", (VALUE(*)())loc_inspect, 0);
    rb_define_global_function("caller_locations", (VALUE(*)())f_caller_locations, -1);
    rb_define_method(rb_eException, "backtrace_locations", (VALUE(*)())exc_backtrace_locations, 0);

    VALUE mMarshal = rb_define_module("Marshal");
    rb_define_module_function(mMarshal, "dump", (VALUE(*)())m_dump, -1);
    rb_define_module_function(mMarshal, "load", (VALUE(*)())m_load, -1);
    rb_define_module_function(mMarshal, "restore", (VALUE(*)())m_load, -1);
    rb_define_const(mMarshal, "MAJOR_VERSION", INT2FIX(MARSHAL_MAJOR));
    rb_define_const(mMarshal, "MINOR_VERSION", INT2FIX(MARSHAL_MINOR));
    id_excl = rb_intern("excl");
    id_begin = rb_intern("begin");
    id_end = rb_intern("end");
    rb_marshal_define_compat(rb_cRange, rb_cObject, range_dumper, range_loader);
    rb_define_method(rb_cFloat, "rationalize", (VALUE(*)())flo_rationalize_m, -1);
    rb_define_method(rb_cInteger, "rationalize", (VALUE(*)())int_rationalize_m, -1);
    rb_define_method(rb_cRational, "rationalize", (VALUE(*)())rat_rationalize_m, -1);

    envobj = rb_obj_alloc(rb_cObject);
    rb_gc_register_address(&envobj);
    rb_extend_object(envobj, rb_mEnumerable);
#define ENVM(n, f, a) rb_define_singleton_method(envobj, n, (VALUE(*)())f, a)
    ENVM("[]", env_aref, 1);
    ENVM("[]=", env_aset, 2);
    ENVM("store", env_aset, 2);
    ENVM("fetch", env_fetch, -1);
    ENVM("key?", env_key_p, 1);
    ENVM("has_key?", env_key_p, 1);
    ENVM("include?", env_key_p, 1);
    ENVM("member?", env_key_p, 1);
    ENVM("value?", env_has_value, 1);
    ENVM("has_value?", env_has_value, 1);
    ENVM("key", env_key, 1);
    ENVM("assoc", env_assoc, 1);
    ENVM("delete", env_delete, 1);
    ENVM("keys", env_keys, 0);
    ENVM("values", env_values, 0);
    ENVM("values_at", env_values_at, -1);
    ENVM("each", env_each_pair, 0);
    ENVM("each_pair", env_each_pair, 0);
    ENVM("each_key", env_each_key, 0);
    ENVM("each_value", env_each_value, 0);
    ENVM("to_h", env_to_h, 0);
    ENVM("to_hash", env_to_h, 0);
    ENVM("to_a", env_to_a, 0);
    ENVM("clear", env_clear_m, 0);
    ENVM("size", env_size, 0);
    ENVM("length", env_size, 0);
    ENVM("empty?", env_empty_p, 0);
    ENVM("inspect", env_inspect, 0);
    ENVM("to_s", env_to_s, 0);
    ENVM("update", env_update, 1);
    ENVM("merge!", env_update, 1);
    ENVM("replace", env_replace, 1);
    ENVM("select", env_select, 0);
    ENVM("filter", env_select, 0);
    ENVM("reject", env_reject, 0);
    ENVM("select!", env_select_bang, 0);
    ENVM("filter!", env_select_bang, 0);
    ENVM("reject!", env_reject_bang, 0);
    ENVM("keep_if", env_keep_if, 0);
    ENVM("delete_if", env_delete_if, 0);
    ENVM("slice", env_slice, -1);
    ENVM("shift", env_shift, 0);
    ENVM("invert", env_invert, 0);
    ENVM("rehash", env_rehash, 0);
#undef ENVM
    rb_define_global_const("ENV", envobj);

    rb_define_global_const("RUBY_VERSION", rb_obj_freeze(rb_usascii_str_new_cstr(ruby_version)));
    rb_define_global_const("RUBY_RELEASE_DATE", rb_obj_freeze(rb_usascii_str_new_cstr(ruby_release_date)));
    rb_define_global_const("RUBY_PLATFORM", rb_obj_freeze(rb_usascii_str_new_cstr(ruby_platform)));
    rb_define_global_const("RUBY_PATCHLEVEL", INT2FIX(ruby_patchlevel));
    rb_define_global_const("RUBY_REVISION", INT2FIX(67958));
    rb_define_global_const("RUBY_DESCRIPTION", rb_obj_freeze(rb_usascii_str_new_cstr(ruby_description)));
    rb_define_global_const("RUBY_COPYRIGHT", rb_obj_freeze(rb_usascii_str_new_cstr(ruby_copyright)));
    rb_define_global_const("RUBY_ENGINE", rb_obj_freeze(rb_usascii_str_new_cstr(ruby_engine)));
    rb_define_global_const("RUBY_ENGINE_VERSION", rb_obj_freeze(rb_usascii_str_new_cstr(ruby_version)));
    ruby_prog_init();
}
