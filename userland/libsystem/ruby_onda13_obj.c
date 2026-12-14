/*
 * mOS libSystem — Ruby.framework (onda 13): Object, Kernel, Module, Class, NilClass/TrueClass/FalseClass,
 * Comparable, Method/UnboundMethod, a hierarquia de exceções (com Errno::*), conversões (rb_convert_type,
 * rb_Integer...), rb_scan_args/rb_get_kwargs, rb_exec_recursive, avisos e $SAFE/taint como no Ruby 2.6.
 */
#include "ruby_onda13.h"

VALUE rb_cNilClass, rb_cTrueClass, rb_cFalseClass, rb_cMethod, rb_cUnboundMethod, rb_cData, rb_cNameErrorMesg;
VALUE rb_mComparable, rb_mErrno;
VALUE rb_eException, rb_eStandardError, rb_eSystemExit, rb_eInterrupt, rb_eSignal, rb_eFatal, rb_eArgError,
    rb_eEOFError, rb_eIndexError, rb_eStopIteration, rb_eKeyError, rb_eRangeError, rb_eIOError, rb_eRuntimeError,
    rb_eFrozenError, rb_eSecurityError, rb_eSystemCallError, rb_eThreadError, rb_eTypeError, rb_eZeroDivError,
    rb_eNotImpError, rb_eNoMemError, rb_eNoMethodError, rb_eFloatDomainError, rb_eLocalJumpError, rb_eSysStackError,
    rb_eRegexpError, rb_eEncodingError, rb_eEncCompatError, rb_eScriptError, rb_eNameError, rb_eSyntaxError,
    rb_eLoadError;
VALUE rb13_eFiberError, rb13_eClosedQueueError;
static VALUE ruby_verbose = Qfalse, ruby_debug = Qfalse;
static int safe_level;
VALUE *rb_ruby_verbose_ptr(void) { return &ruby_verbose; }
VALUE *rb_ruby_debug_ptr(void) { return &ruby_debug; }

/* ------------------------------------------------------------------ alocação e instâncias */
static VALUE obj_alloc_default(VALUE klass) {
    VALUE o = rb13_newobj(klass, T_OBJECT);
    ROBJECT(o)->as.heap.numiv = 0;
    ROBJECT(o)->as.heap.ivptr = NULL;
    ROBJECT(o)->as.heap.iv_index_tbl = NULL;
    return o;
}
VALUE rb_obj_alloc(VALUE klass) {
    if (SPECIAL_CONST_P(klass) || BUILTIN_TYPE(klass) != T_CLASS)
        rb_raise(rb_eTypeError, "wrong argument type %s (expected Class)", rb_obj_classname(klass));
    if (RBASIC(klass)->flags & FL_SINGLETON) rb_raise(rb_eTypeError, "can't create instance of singleton class");
    VALUE (*a)(VALUE) = rb_get_alloc_func(klass);
    if (!a) rb_raise(rb_eTypeError, "allocator undefined for %s", rb_class2name(klass));
    VALUE o = a(klass);
    if (rb_obj_class(o) != rb_class_real(klass))
        rb_raise(rb_eTypeError, "wrong instance allocation");
    return o;
}
VALUE (*rb_get_alloc_func(VALUE klass))(VALUE);
void rb_obj_call_init(VALUE obj, int argc, const VALUE *argv) {
    rb13_block_t *b = rb13_cur_block();
    rb13_call(obj, rb13_id_initialize, argc, argv, b, CALL_FCALL);
}
VALUE rb_class_new_instance(int argc, const VALUE *argv, VALUE klass) {
    VALUE o = rb_obj_alloc(klass);
    rb13_call(o, rb13_id_initialize, argc, argv, rb13_th->passed_blk, CALL_FCALL);
    return o;
}
static VALUE class_new_instance_m(int argc, const VALUE *argv, VALUE klass) {
    VALUE o = rb_obj_alloc(klass);
    rb13_call(o, rb13_id_initialize, argc, argv, rb13_cur_block(), CALL_FCALL);
    return o;
}
static VALUE class_allocate_m(VALUE klass) { return rb_obj_alloc(klass); }
static VALUE obj_dummy_init(int argc, const VALUE *argv, VALUE self) { (void)argc; (void)argv; (void)self; return Qnil; }

/* ------------------------------------------------------------------ igualdade, hash, inspect */
int rb13_obj_equal(VALUE a, VALUE b) { return a == b || RTEST(rb_equal(a, b)); }
VALUE rb_equal(VALUE a, VALUE b) {
    if (a == b) return Qtrue;
    if (FIXNUM_P(a) && FIXNUM_P(b)) return Qfalse;
    if (STATIC_SYM_P(a) && STATIC_SYM_P(b)) return Qfalse;
    VALUE r = rb_funcall(a, rb13_id_eq, 1, b);
    return RB_BOOL(RTEST(r));
}
int rb_eql(VALUE a, VALUE b) {
    if (a == b) return 1;
    if (FIXNUM_P(a) && FIXNUM_P(b)) return 0;
    return RTEST(rb_funcall(a, rb13_id_eql, 1, b));
}
VALUE rb_obj_equal(VALUE a, VALUE b) { return RB_BOOL(a == b); }
static VALUE obj_not(VALUE a) { return RB_BOOL(!RTEST(a)); }
static VALUE obj_neq(VALUE a, VALUE b) { return RB_BOOL(!RTEST(rb_funcall(a, rb13_id_eq, 1, b))); }
static VALUE obj_eqq(VALUE a, VALUE b) { return rb_equal(a, b); }
static VALUE obj_match(VALUE a, VALUE b) { (void)a; (void)b; return Qnil; }
static VALUE obj_nmatch(VALUE a, VALUE b) { return RB_BOOL(!RTEST(rb_funcall(a, rb13_id_match, 1, b))); }
VALUE rb_obj_id(VALUE o) {
    if (FIXNUM_P(o)) return LONG2NUM(2 * FIX2LONG(o) + 1);
    if (SPECIAL_CONST_P(o)) return LONG2NUM((long)o);
    return LONG2NUM((long)(o >> 3) * 2);
}
static VALUE obj_hash(VALUE o) {
    st_index_t h = st_hash_uint(st_hash_start(0x9e3779b9), (st_index_t)o);
    return LONG2FIX((long)(st_hash_end(h) >> 2));
}
VALUE rb_hash(VALUE obj) {
    VALUE h = rb_funcall(obj, rb13_id_hash, 0);
    if (FIXNUM_P(h)) return h;
    if (BIGNUM_P(h)) return LONG2FIX((long)(RBIGNUM(h)->d[0] ^ (RBIGNUM(h)->len > 1 ? RBIGNUM(h)->d[1] : 0)));
    return rb_to_int(h);
}
VALUE rb_any_to_s(VALUE o) {
    const char *cn = rb_obj_classname(o);
    return rb_sprintf("#<%s:%p>", cn, (void *)o);
}
VALUE rb_inspect(VALUE v) {
    VALUE s = rb_obj_as_string(rb_funcall(v, rb13_id_inspect, 0));
    return s;
}
static int inspect_iv_i(ID id, VALUE v, st_data_t a) {
    VALUE s = (VALUE)a;
    if (!rb_is_instance_id(id)) return ST_CONTINUE;
    if (RSTRING_PTR(s)[0] == '-') RSTRING_PTR(s)[0] = '#';
    else rb_str_cat(s, ",", 1);
    rb_str_cat(s, " ", 1);
    rb_str_append(s, rb_id2str(id));
    rb_str_cat(s, "=", 1);
    rb_str_append(s, rb_inspect(v));
    return ST_CONTINUE;
}
VALUE rb_exec_recursive(VALUE (*func)(VALUE, VALUE, int), VALUE obj, VALUE arg);
static VALUE inspect_obj_body(VALUE obj, VALUE dummy, int recur) {
    (void)dummy;
    VALUE s = rb_sprintf("-<%s:%p", rb_obj_classname(obj), (void *)obj);
    if (recur) {
        RSTRING_PTR(s)[0] = '#';
        rb_str_cat(s, " ...>", 5);
        return s;
    }
    rb_ivar_foreach(obj, (int (*)())inspect_iv_i, (st_data_t)s);
    RSTRING_PTR(s)[0] = '#';
    rb_str_cat(s, ">", 1);
    return s;
}
void rb_ivar_foreach(VALUE obj, int (*func)(), st_data_t arg);
size_t rb_ivar_count(VALUE obj);
static VALUE obj_inspect(VALUE obj) {
    if (!SPECIAL_CONST_P(obj) && rb_ivar_count(obj) > 0) {
        rb_me_t *me = rb13_method_entry(rb13_class_of(obj), rb13_id_to_s, NULL);
        if (me && me->basic) return rb_exec_recursive(inspect_obj_body, obj, Qnil);
    }
    return rb_funcall(obj, rb13_id_to_s, 0);
}
VALUE rb_obj_as_string(VALUE v) {
    if (STRING_P(v)) return v;
    VALUE s = rb_funcall(v, rb13_id_to_s, 0);
    if (!STRING_P(s)) return rb_any_to_s(v);
    return s;
}
VALUE rb13_obj_to_s_call(VALUE v) { return rb_obj_as_string(v); }

/* ------------------------------------------------------------------ congelar, taint, cópia */
VALUE rb_obj_freeze(VALUE o) {
    if (!SPECIAL_CONST_P(o)) {
        RBASIC(o)->flags |= FL_FREEZE;
        rb_freeze_singleton_class(o);
    }
    return o;
}
void rb_freeze_singleton_class(VALUE x);
VALUE rb_obj_frozen_p(VALUE o) { return RB_BOOL(OBJ_FROZEN(o)); }
VALUE rb_obj_taint(VALUE o) {
    if (!SPECIAL_CONST_P(o) && !(RBASIC(o)->flags & FL_TAINT)) {
        rb13_check_frozen(o);
        RBASIC(o)->flags |= FL_TAINT;
    }
    return o;
}
VALUE rb_obj_tainted(VALUE o) { return RB_BOOL(!SPECIAL_CONST_P(o) && (RBASIC(o)->flags & FL_TAINT)); }
VALUE rb_obj_untaint(VALUE o) {
    if (!SPECIAL_CONST_P(o) && (RBASIC(o)->flags & FL_TAINT)) {
        rb13_check_frozen(o);
        RBASIC(o)->flags &= ~FL_TAINT;
    }
    return o;
}
/* no 2.6 "untrust" é sinônimo de taint */
VALUE rb_obj_untrust(VALUE o) { return rb_obj_taint(o); }
VALUE rb_obj_untrusted(VALUE o) { return rb_obj_tainted(o); }
VALUE rb_obj_trust(VALUE o) { return rb_obj_untaint(o); }
void rb_obj_infect(VALUE victim, VALUE carrier) {
    if (!SPECIAL_CONST_P(victim) && !SPECIAL_CONST_P(carrier) && (RBASIC(carrier)->flags & FL_TAINT))
        RBASIC(victim)->flags |= FL_TAINT;
}
int rb_safe_level(void) { return safe_level; }
void rb_set_safe_level_force(int l) { safe_level = l; }
void rb_set_safe_level(int l) {
    if (l > safe_level) {
        if (l > 1) rb_raise(rb_eArgError, "$SAFE=2 to 4 are obsolete");
        safe_level = l;
    } else if (l < safe_level) {
        rb_raise(rb_eSecurityError, "tried to downgrade safe level from %d to %d", safe_level, l);
    }
}
void ruby_safe_level_2_warning(void) { rb_warn("$SAFE=2 to 4 are obsolete"); }
void rb_check_safe_obj(VALUE x) {
    if (safe_level > 0 && RTEST(rb_obj_tainted(x)))
        rb_raise(rb_eSecurityError, "Insecure operation - %s", rb_id2name(rb_frame_this_func()) ? rb_id2name(rb_frame_this_func()) : "?");
}
ID rb_frame_this_func(void);
VALUE rb_obj_setup(VALUE obj, VALUE klass, VALUE type);
static VALUE init_copy_m(VALUE obj, VALUE orig) {
    if (obj == orig) return obj;
    rb13_check_frozen(obj);
    if (BUILTIN_TYPE(obj) != BUILTIN_TYPE(orig) || rb_obj_class(obj) != rb_obj_class(orig))
        rb_raise(rb_eTypeError, "initialize_copy should take same class object");
    return obj;
}
VALUE rb_obj_init_copy(VALUE obj, VALUE orig) { return init_copy_m(obj, orig); }
static VALUE copy_object(VALUE obj, int clone, int freeze) {
    if (SPECIAL_CONST_P(obj)) return obj;
    int t = BUILTIN_TYPE(obj);
    if (t == T_FLOAT || t == T_BIGNUM || t == T_SYMBOL) return obj;
    VALUE klass = rb_obj_class(obj);
    VALUE n;
    switch (t) {
    case T_OBJECT: n = obj_alloc_default(klass); break;
    case T_CLASS: case T_MODULE: {
        n = rb13_class_boot(RCLASS_SUPER_RAW(obj), t);
        RBASIC(n)->klass = RBASIC(obj)->klass;
        rclass_ext *x = RCLASS_EXT(obj), *y = RCLASS_EXT(n);
        if (x->m_tbl) {
            y->m_tbl = st_init_numtable();
            st_data_t k, v;
            st_index_t i = 0;
            while (rb13_st_next(x->m_tbl, &i, &k, &v)) {
                rb_me_t *me = malloc(sizeof *me);
                *me = *(rb_me_t *)v;
                if (me->owner == obj) me->owner = n;
                st_insert(y->m_tbl, k, (st_data_t)me);
            }
        }
        if (x->const_tbl) y->const_tbl = st_copy(x->const_tbl);
        if (x->iv_tbl) y->iv_tbl = st_copy(x->iv_tbl);
        y->allocator = x->allocator;
        if (t == T_CLASS && !(RBASIC(obj)->flags & FL_SINGLETON)) {
            VALUE meta = rb_singleton_class(n);
            (void)meta;
        }
        break;
    }
    default: {
        n = rb_obj_alloc(klass);
        break;
    }
    }
    if (t == T_OBJECT || t == T_CLASS || t == T_MODULE || (RBASIC(obj)->flags & FL_EXIVAR)) {
        if (t == T_OBJECT) rb13_copy_ivars(n, obj);
        else if (RBASIC(obj)->flags & FL_EXIVAR) rb_copy_generic_ivar(n, obj);
    }
    RBASIC(n)->flags |= RBASIC(obj)->flags & FL_TAINT;
    if (clone) {
        VALUE sk = RBASIC(obj)->klass;
        if ((RBASIC(sk)->flags & FL_SINGLETON) && t != T_CLASS) {
            VALUE ns = rb_singleton_class(n);
            VALUE cp = copy_object(sk, 0, 0);
            RCLASS_EXT(ns)->m_tbl = RCLASS_EXT(cp)->m_tbl;
            RCLASS(ns)->super = RCLASS_SUPER_RAW(sk);
            rb_clear_method_cache_by_class(ns);
        }
    }
    rb_funcall(n, rb13_id_initialize_copy, 1, obj);
    if (clone && freeze && OBJ_FROZEN(obj)) RBASIC(n)->flags |= FL_FREEZE;
    return n;
}
void rb_copy_generic_ivar(VALUE clone, VALUE obj);
void rb_clear_method_cache_by_class(VALUE klass);
VALUE rb_obj_dup(VALUE o) { return copy_object(o, 0, 0); }
VALUE rb_obj_clone(VALUE o) { return copy_object(o, 1, 1); }
VALUE rb13_opt_hash_arg(int *argc, const VALUE *argv);
static VALUE obj_clone_m(int argc, const VALUE *argv, VALUE o) {
    int freeze = 1;
    if (argc > 0) {
        VALUE h = rb_check_hash_type(argv[argc - 1]);
        if (!NIL_P(h)) {
            VALUE f = rb_hash_lookup2(h, rb_id2sym(rb_intern("freeze")), Qundef);
            if (f == Qfalse) freeze = 0;
            else if (f != Qundef && f != Qtrue) rb_raise(rb_eArgError, "unexpected value for freeze: %s", rb_obj_classname(f));
            argc--;
        }
    }
    rb13_check_arity(argc, 0, 0);
    return copy_object(o, 1, freeze);
}
VALUE rb_mod_init_copy(VALUE clone, VALUE orig) {
    rb_obj_init_copy(clone, orig);
    return clone;
}

/* ------------------------------------------------------------------ conversões */
static const char *type_name(int t) {
    switch (t) {
    case T_NIL: return "nil"; case T_OBJECT: return "Object"; case T_CLASS: return "Class"; case T_ICLASS: return "iClass";
    case T_MODULE: return "Module"; case T_FLOAT: return "Float"; case T_STRING: return "String";
    case T_REGEXP: return "Regexp"; case T_ARRAY: return "Array"; case T_FIXNUM: return "Integer";
    case T_HASH: return "Hash"; case T_STRUCT: return "Struct"; case T_BIGNUM: return "Integer";
    case T_FILE: return "File"; case T_TRUE: return "true"; case T_FALSE: return "false";
    case T_SYMBOL: return "Symbol"; case T_DATA: return "Data"; case T_MATCH: return "MatchData";
    case T_RATIONAL: return "Rational"; case T_COMPLEX: return "Complex";
    default: return NULL;
    }
}
static const char *display_name(VALUE v) {
    if (NIL_P(v)) return "nil";
    if (v == Qtrue) return "true";
    if (v == Qfalse) return "false";
    return rb_obj_classname(v);
}
VALUE rb13_typeerr(VALUE v, const char *want) {
    rb_raise(rb_eTypeError, "wrong argument type %s (expected %s)", display_name(v), want);
}
void rb_check_type(VALUE v, int t) {
    int a = rb13_type(v);
    if (a == t) return;
    if (t == T_FIXNUM && a == T_BIGNUM) return;
    if (t == T_DATA && a == T_DATA) return;
    const char *n = type_name(t);
    if (!n) rb_bug("unknown type 0x%x (0x%x given)", t, a);
    rb13_typeerr(v, n);
}
static VALUE convert_type_with_id(VALUE v, const char *tname, ID m, int raise) {
    VALUE r = rb_check_funcall(v, m, 0, NULL);
    if (r == Qundef) {
        if (raise) {
            const char *msg = (m == rb13_id_to_ary || m == rb13_id_to_str || m == rb13_id_to_hash || m == rb13_id_to_int ||
                               m == rb13_id_to_sym) ? "implicit conversion of" : "can't convert";
            if (NIL_P(v) || v == Qtrue || v == Qfalse)
                rb_raise(rb_eTypeError, "%s %s into %s", msg, display_name(v), tname);
            rb_raise(rb_eTypeError, "%s %s into %s", msg, rb_obj_classname(v), tname);
        }
        return Qnil;
    }
    return r;
}
VALUE rb_convert_type(VALUE v, int t, const char *tname, const char *method) {
    if (rb13_type(v) == t) return v;
    VALUE r = convert_type_with_id(v, tname, rb_intern(method), 1);
    if (rb13_type(r) != t)
        rb_raise(rb_eTypeError, "can't convert %s to %s (%s#%s gives %s)", rb_obj_classname(v), tname,
                 rb_obj_classname(v), method, rb_obj_classname(r));
    return r;
}
VALUE rb_check_convert_type(VALUE v, int t, const char *tname, const char *method) {
    if (rb13_type(v) == t && t != T_DATA) return v;
    VALUE r = convert_type_with_id(v, tname, rb_intern(method), 0);
    if (NIL_P(r)) return Qnil;
    if (rb13_type(r) != t)
        rb_raise(rb_eTypeError, "can't convert %s to %s (%s#%s gives %s)", rb_obj_classname(v), tname,
                 rb_obj_classname(v), method, rb_obj_classname(r));
    return r;
}
VALUE rb_to_int(VALUE v) {
    if (INTEGER_P(v)) return v;
    VALUE r = convert_type_with_id(v, "Integer", rb13_id_to_int, 1);
    if (!INTEGER_P(r))
        rb_raise(rb_eTypeError, "can't convert %s to Integer (%s#to_int gives %s)", rb_obj_classname(v), rb_obj_classname(v),
                 rb_obj_classname(r));
    return r;
}
VALUE rb_check_to_int(VALUE v) {
    if (INTEGER_P(v)) return v;
    VALUE r = rb_check_funcall(v, rb13_id_to_int, 0, NULL);
    return INTEGER_P(r) ? r : Qnil;
}
VALUE rb_check_to_integer(VALUE v, const char *m) {
    if (INTEGER_P(v)) return v;
    VALUE r = rb_check_funcall(v, rb_intern(m), 0, NULL);
    return INTEGER_P(r) ? r : Qnil;
}
VALUE rb_to_float(VALUE v) {
    if (FLOAT_P(v)) return v;
    if (INTEGER_P(v)) return DBL2NUM(rb_num2dbl(v));
    if (STRING_P(v)) rb_raise(rb_eTypeError, "can't convert String into Float");
    if (NIL_P(v)) rb_raise(rb_eTypeError, "can't convert nil into Float");
    if (v == Qtrue || v == Qfalse) rb_raise(rb_eTypeError, "can't convert %s into Float", display_name(v));
    if (!RTEST(rb_obj_is_kind_of(v, rb_cNumeric))) rb_raise(rb_eTypeError, "can't convert %s into Float", rb_obj_classname(v));
    VALUE r = convert_type_with_id(v, "Float", rb13_id_to_f, 1);
    if (!FLOAT_P(r)) rb_raise(rb_eTypeError, "can't convert %s to Float (%s#to_f gives %s)", rb_obj_classname(v), rb_obj_classname(v), rb_obj_classname(r));
    return r;
}
VALUE rb_check_to_float(VALUE v) {
    if (FLOAT_P(v)) return v;
    if (!RTEST(rb_obj_is_kind_of(v, rb_cNumeric))) return Qnil;
    VALUE r = rb_check_funcall(v, rb13_id_to_f, 0, NULL);
    return FLOAT_P(r) ? r : Qnil;
}
VALUE rb_Integer(VALUE v) {
    if (INTEGER_P(v)) return v;
    if (FLOAT_P(v)) {
        double d = rb_float_value(v);
        if (d != d || d == 1.0 / 0.0 || d == -1.0 / 0.0) rb_raise(rb_eFloatDomainError, "%s", RSTRING_PTR(rb13_flo_to_s(d)));
        return rb_dbl2big(d);
    }
    if (STRING_P(v)) return rb_str_to_inum(v, 0, 1);
    if (NIL_P(v)) rb_raise(rb_eTypeError, "can't convert nil into Integer");
    VALUE r = rb_check_funcall(v, rb13_id_to_int, 0, NULL);
    if (INTEGER_P(r)) return r;
    r = rb_check_funcall(v, rb13_id_to_i, 0, NULL);
    if (INTEGER_P(r)) return r;
    if (r == Qundef) rb_raise(rb_eTypeError, "can't convert %s into Integer", rb_obj_classname(v));
    rb_raise(rb_eTypeError, "can't convert %s to Integer (%s#to_i gives %s)", rb_obj_classname(v), rb_obj_classname(v), rb_obj_classname(r));
}
VALUE rb_Float(VALUE v) {
    if (FLOAT_P(v)) return v;
    if (INTEGER_P(v)) return DBL2NUM(rb_num2dbl(v));
    if (STRING_P(v)) return DBL2NUM(rb_str_to_dbl(v, 1));
    if (NIL_P(v)) rb_raise(rb_eTypeError, "can't convert nil into Float");
    return rb_to_float(v);
}
VALUE rb_String(VALUE v) {
    VALUE s = rb_check_string_type(v);
    if (NIL_P(s)) s = rb_convert_type(v, T_STRING, "String", "to_s");
    return s;
}
VALUE rb_Array(VALUE v) {
    VALUE a = rb_check_array_type(v);
    if (!NIL_P(a)) return a;
    a = rb_check_funcall(v, rb13_id_to_a, 0, NULL);
    if (a != Qundef && !NIL_P(a)) {
        if (!ARRAY_P(a)) rb_raise(rb_eTypeError, "can't convert %s to Array (%s#to_a gives %s)", rb_obj_classname(v), rb_obj_classname(v), rb_obj_classname(a));
        return a;
    }
    return rb_ary_new_from_values(1, &v);
}
VALUE rb_Hash(VALUE v) {
    if (NIL_P(v)) return rb_hash_new();
    VALUE h = rb_check_hash_type(v);
    if (NIL_P(h)) {
        if (ARRAY_P(v) && RARRAY_LEN(v) == 0) return rb_hash_new();
        rb_raise(rb_eTypeError, "can't convert %s into Hash", rb_obj_classname(v));
    }
    return h;
}
static VALUE f_integer(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 1, 3);
    int exc = 1;
    if (argc > 1) {
        VALUE h = rb_check_hash_type(argv[argc - 1]);
        if (!NIL_P(h)) { exc = rb_hash_lookup2(h, rb_id2sym(rb_intern("exception")), Qtrue) != Qfalse; argc--; }
    }
    if (!exc) {
        int st;
        VALUE a = argv[0];
        VALUE r = argc > 1 && !NIL_P(argv[1]) ? Qnil : rb_protect(rb_Integer, a, &st);
        if (argc > 1 && !NIL_P(argv[1])) { VALUE s = rb_check_string_type(a); return NIL_P(s) ? Qnil : rb_str_to_inum(s, NUM2INT(argv[1]), 0); }
        if (st) { rb_set_errinfo(Qnil); return Qnil; }
        return r;
    }
    if (argc > 1 && !NIL_P(argv[1])) {
        VALUE s = rb_check_string_type(argv[0]);
        if (NIL_P(s)) rb_raise(rb_eArgError, "base specified for non string value");
        return rb_str_to_inum(s, NUM2INT(argv[1]), 1);
    }
    return rb_Integer(argv[0]);
}
static VALUE f_float(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 1, 2);
    if (argc == 2) {
        VALUE h = rb_check_hash_type(argv[1]);
        if (!NIL_P(h) && rb_hash_lookup2(h, rb_id2sym(rb_intern("exception")), Qtrue) == Qfalse) {
            int st;
            VALUE r = rb_protect(rb_Float, argv[0], &st);
            if (st) { rb_set_errinfo(Qnil); return Qnil; }
            return r;
        }
    }
    return rb_Float(argv[0]);
}
static VALUE f_string(VALUE self, VALUE v) { (void)self; return rb_String(v); }
static VALUE f_array(VALUE self, VALUE v) { (void)self; return rb_Array(v); }
static VALUE f_hash(VALUE self, VALUE v) { (void)self; return rb_Hash(v); }

/* ------------------------------------------------------------------ rb_scan_args / kwargs */
int rb_scan_args(int argc, const VALUE *argv, const char *fmt, ...) {
    const char *p = fmt;
    int n_lead = 0, n_opt = 0, n_trail = 0, f_var = 0, f_hash = 0, f_block = 0;
    if (*p >= '0' && *p <= '9') {
        n_lead = *p++ - '0';
        if (*p >= '0' && *p <= '9') {
            n_opt = *p++ - '0';
        }
    }
    if (*p == '*') { f_var = 1; p++; }
    if (*p >= '0' && *p <= '9') n_trail = *p++ - '0';
    if (*p == ':') { f_hash = 1; p++; }
    if (*p == '&') { f_block = 1; p++; }
    if (*p) rb_bug("bad scan arg format: %s", fmt);
    int n_mand = n_lead + n_trail;
    VALUE hash = Qnil;
    if (f_hash && argc > n_mand) {
        VALUE last = argv[argc - 1];
        VALUE h = rb_check_hash_type(last);
        if (!NIL_P(h)) {
            /* só chaves Symbol vão para as palavras-chave, como no 2.6 */
            VALUE keys = rb13_hash_keys(h);
            int allsym = 1;
            for (long i = 0; i < RARRAY_LEN(keys); i++) if (!SYMBOL_P(RARRAY_AREF(keys, i))) allsym = 0;
            if (allsym) { hash = rb_hash_dup(h); argc--; }
        }
    }
    if (argc < n_mand || (!f_var && argc > n_mand + n_opt)) rb_error_arity(argc, n_mand, f_var ? -1 : n_mand + n_opt);
    va_list ap;
    va_start(ap, fmt);
    int i = 0;
    for (int k = 0; k < n_lead; k++) { VALUE *v = va_arg(ap, VALUE *); if (v) *v = argv[i]; i++; }
    for (int k = 0; k < n_opt; k++) {
        VALUE *v = va_arg(ap, VALUE *);
        if (argc - i > n_trail) { if (v) *v = argv[i]; i++; }
        else if (v) *v = Qnil;
    }
    if (f_var) {
        long nv = argc - i - n_trail;
        VALUE *v = va_arg(ap, VALUE *);
        if (nv > 0) { if (v) *v = rb_ary_new_from_values(nv, argv + i); i += (int)nv; }
        else if (v) *v = rb_ary_new();
    }
    for (int k = 0; k < n_trail; k++) { VALUE *v = va_arg(ap, VALUE *); if (v) *v = argv[i]; i++; }
    if (f_hash) { VALUE *v = va_arg(ap, VALUE *); if (v) *v = hash; }
    if (f_block) {
        VALUE *v = va_arg(ap, VALUE *);
        if (v) *v = rb_block_given_p() ? rb_block_proc() : Qnil;
    }
    va_end(ap);
    return argc;
}
VALUE rb_extract_keywords(VALUE *orighash) {
    VALUE h = *orighash;
    if (NIL_P(h) || RHASH(h)->tbl == NULL || RHASH(h)->tbl->num_entries == 0) { *orighash = 0; return h; }
    VALUE kw = rb_hash_new(), rest = rb_hash_new();
    VALUE keys = rb13_hash_keys(h);
    for (long i = 0; i < RARRAY_LEN(keys); i++) {
        VALUE k = RARRAY_AREF(keys, i);
        rb_hash_aset(SYMBOL_P(k) ? kw : rest, k, rb_hash_aref(h, k));
    }
    *orighash = RHASH(rest)->tbl->num_entries ? rest : 0;
    return RHASH(kw)->tbl->num_entries ? kw : 0;
}
int rb_get_kwargs(VALUE keyword_hash, const ID *table, int required, int optional, VALUE *values) {
    int rest = optional < 0;
    if (rest) optional = -1 - optional;
    int found = 0;
    VALUE missing = Qnil;
    if (values) for (int i = 0; i < required + optional; i++) values[i] = Qundef;
    for (int i = 0; i < required; i++) {
        VALUE k = rb_id2sym(table[i]);
        VALUE v = NIL_P(keyword_hash) || !keyword_hash ? Qundef : rb_hash_lookup2(keyword_hash, k, Qundef);
        if (v == Qundef) {
            if (NIL_P(missing)) missing = rb_ary_new();
            rb_ary_push(missing, k);
            continue;
        }
        if (values) values[i] = v;
        if (keyword_hash && !NIL_P(keyword_hash) && values) rb_hash_delete(keyword_hash, k);
        found++;
    }
    if (!NIL_P(missing)) {
        VALUE m = rb_ary_join(rb_funcall(missing, rb_intern("map"), 0), rb_str_new_cstr(", "));
        (void)m;
        VALUE names = rb_str_new(0, 0);
        for (long i = 0; i < RARRAY_LEN(missing); i++) {
            if (i) rb_str_cat(names, ", ", 2);
            rb_str_append(names, rb_sym2str(RARRAY_AREF(missing, i)));
        }
        rb_raise(rb_eArgError, "missing keyword%s: %s", RARRAY_LEN(missing) > 1 ? "s" : "", RSTRING_PTR(names));
    }
    if (keyword_hash && !NIL_P(keyword_hash)) {
        for (int i = 0; i < optional; i++) {
            VALUE k = rb_id2sym(table[required + i]);
            VALUE v = rb_hash_lookup2(keyword_hash, k, Qundef);
            if (v == Qundef) continue;
            if (values) { values[required + i] = v; rb_hash_delete(keyword_hash, k); }
            found++;
        }
        if (!rest && values && rb_hash_size_num(keyword_hash) > 0) {
            VALUE keys = rb13_hash_keys(keyword_hash);
            VALUE names = rb_str_new(0, 0);
            for (long i = 0; i < RARRAY_LEN(keys); i++) {
                if (i) rb_str_cat(names, ", ", 2);
                rb_str_append(names, rb_inspect(RARRAY_AREF(keys, i)));
            }
            rb_raise(rb_eArgError, "unknown keyword%s: %s", RARRAY_LEN(keys) > 1 ? "s" : "", RSTRING_PTR(names));
        }
    }
    return found;
}

/* ------------------------------------------------------------------ recursão protegida */
static VALUE recursive_list(void) {
    rb13_thread_t *t = rb13_th;
    if (!t->recursive) t->recursive = st_init_numtable();
    return Qnil;
}
static int rec_check(VALUE key) {
    st_data_t v;
    return st_lookup(rb13_th->recursive, (st_data_t)key, &v) && v > 0;
}
static void rec_push(VALUE key) {
    st_data_t v = 0;
    st_lookup(rb13_th->recursive, (st_data_t)key, &v);
    st_insert(rb13_th->recursive, (st_data_t)key, v + 1);
}
static void rec_pop(VALUE key) {
    st_data_t v = 0, k = key;
    if (st_lookup(rb13_th->recursive, (st_data_t)key, &v) && v > 1) st_insert(rb13_th->recursive, k, v - 1);
    else st_delete(rb13_th->recursive, &k, NULL);
}
static VALUE outer_tag;
static VALUE exec_recursive(VALUE (*func)(VALUE, VALUE, int), VALUE obj, VALUE pairid, VALUE arg, int outer) {
    recursive_list();
    VALUE key = NIL_P(pairid) ? obj : (VALUE)((obj * 31) ^ (pairid * 7) ^ 1);
    if (outer) {
        if (rec_check(outer_tag ^ key)) rb_throw_obj(rb_id2sym(rb_intern("__recursive_outer")), Qnil);
    }
    if (rec_check(key)) return func(obj, arg, 1);
    rec_push(key);
    rb13_tag_t tag;
    volatile VALUE r = Qnil;
    RB13_PUSH_TAG(tag);
    int st = RB13_EXEC_TAG(tag);
    if (st == 0) r = func(obj, arg, 0);
    RB13_POP_TAG(tag);
    rec_pop(key);
    if (st) rb13_jump(st, tag.val, tag.target);
    return r;
}
VALUE rb_exec_recursive(VALUE (*func)(VALUE, VALUE, int), VALUE obj, VALUE arg) { return exec_recursive(func, obj, Qnil, arg, 0); }
VALUE rb_exec_recursive_paired(VALUE (*func)(VALUE, VALUE, int), VALUE obj, VALUE paired, VALUE arg) {
    return exec_recursive(func, obj, rb_obj_id(paired), arg, 0);
}
VALUE rb_exec_recursive_outer(VALUE (*func)(VALUE, VALUE, int), VALUE obj, VALUE arg) { return exec_recursive(func, obj, Qnil, arg, 0); }
VALUE rb_exec_recursive_paired_outer(VALUE (*func)(VALUE, VALUE, int), VALUE obj, VALUE paired, VALUE arg) {
    return exec_recursive(func, obj, rb_obj_id(paired), arg, 0);
}

/* ------------------------------------------------------------------ avisos */
static void warn_print(const char *kind, const char *fmt, va_list ap) {
    VALUE m = rb_vsprintf(fmt, ap);
    VALUE s = rb_sprintf("%s:%d: %s", rb13_cur_file(), rb13_cur_line(), kind);
    rb_str_append(s, m);
    rb_str_cat(s, "\n", 1);
    if (rb_stderr && !NIL_P(rb_stderr) && rb13_ready()) rb13_io_write(rb_stderr, s);
    else rb13_io_write_fd(2, RSTRING_PTR(s), RSTRING_LEN(s));
}
void rb_warn(const char *fmt, ...) {
    if (NIL_P(ruby_verbose)) return;
    va_list ap;
    va_start(ap, fmt);
    warn_print("warning: ", fmt, ap);
    va_end(ap);
}
void rb_warning(const char *fmt, ...) {
    if (!RTEST(ruby_verbose)) return;
    va_list ap;
    va_start(ap, fmt);
    warn_print("warning: ", fmt, ap);
    va_end(ap);
}
void rb_compile_warn(const char *file, int line, const char *fmt, ...) {
    if (NIL_P(ruby_verbose)) return;
    va_list ap;
    va_start(ap, fmt);
    VALUE m = rb_vsprintf(fmt, ap);
    va_end(ap);
    VALUE s = rb_sprintf("%s:%d: warning: %s\n", file, line, RSTRING_PTR(m));
    rb13_io_write_fd(2, RSTRING_PTR(s), RSTRING_LEN(s));
}
void rb_compile_warning(const char *file, int line, const char *fmt, ...) {
    if (!RTEST(ruby_verbose)) return;
    va_list ap;
    va_start(ap, fmt);
    VALUE m = rb_vsprintf(fmt, ap);
    va_end(ap);
    VALUE s = rb_sprintf("%s:%d: warning: %s\n", file, line, RSTRING_PTR(m));
    rb13_io_write_fd(2, RSTRING_PTR(s), RSTRING_LEN(s));
}
void rb_sys_warning(const char *fmt, ...) {
    if (!RTEST(ruby_verbose)) return;
    int e = rb13_errno;
    va_list ap;
    va_start(ap, fmt);
    VALUE m = rb_vsprintf(fmt, ap);
    va_end(ap);
    VALUE s = rb_sprintf("%s:%d: warning: %s: %s\n", rb13_cur_file(), rb13_cur_line(), RSTRING_PTR(m), strerror(e));
    rb13_io_write_fd(2, RSTRING_PTR(s), RSTRING_LEN(s));
}

/* ------------------------------------------------------------------ comparação */
int rb_cmpint(VALUE val, VALUE a, VALUE b) {
    if (NIL_P(val)) rb_cmperr(a, b);
    if (FIXNUM_P(val)) { long l = FIX2LONG(val); return l > 0 ? 1 : l < 0 ? -1 : 0; }
    if (BIGNUM_P(val)) return RBIGNUM(val)->sign ? 1 : -1;
    if (RTEST(rb_funcall(val, '>', 1, INT2FIX(0)))) return 1;
    if (RTEST(rb_funcall(val, '<', 1, INT2FIX(0)))) return -1;
    return 0;
}
void rb_cmperr(VALUE a, VALUE b) {
    VALUE cn;
    if (SPECIAL_CONST_P(b) || FLOAT_P(b)) cn = rb_inspect(b);
    else cn = rb_obj_class(b) ? rb_class_name(rb_obj_class(b)) : rb_str_new_cstr("?");
    rb_raise(rb_eArgError, "comparison of %s with %s failed", rb_obj_classname(a), RSTRING_PTR(cn));
}
VALUE rb13_cmp(VALUE a, VALUE b) {
    VALUE c = rb_funcall(a, rb13_id_cmp, 1, b);
    if (NIL_P(c)) rb_cmperr(a, b);
    return c;
}
static VALUE cmp_eq_body(VALUE a, VALUE ab, int recur) {
    (void)a;
    if (recur) return Qnil;
    VALUE c = rb_check_funcall(RARRAY_AREF(ab, 0), rb13_id_cmp, 1, &RARRAY_PTR(ab)[1]);
    return c;
}
static VALUE cmp_equal(VALUE a, VALUE b) {
    if (a == b) return Qtrue;
    VALUE ab = rb_assoc_new(a, b);
    VALUE c = rb_exec_recursive_paired(cmp_eq_body, a, b, ab);
    if (NIL_P(c) || c == Qundef) return Qfalse;
    return RB_BOOL(rb_cmpint(c, a, b) == 0);
}
static VALUE cmp_body_wrap(VALUE a, VALUE b, int recur) {
    if (recur) return Qnil;
    VALUE x = RARRAY_AREF(a, 0), y = RARRAY_AREF(a, 1);
    (void)b;
    VALUE r = rb_check_funcall(x, rb13_id_cmp, 1, &y);
    return r == Qundef ? Qnil : r;
}
static int cmp_get(VALUE a, VALUE b) {
    VALUE pair = rb_assoc_new(a, b);
    VALUE c = exec_recursive(cmp_body_wrap, pair, Qnil, Qnil, 0);
    if (NIL_P(c)) rb_cmperr(a, b);
    return rb_cmpint(c, a, b);
}
static VALUE cmp_gt(VALUE a, VALUE b) { return RB_BOOL(cmp_get(a, b) > 0); }
static VALUE cmp_ge(VALUE a, VALUE b) { return RB_BOOL(cmp_get(a, b) >= 0); }
static VALUE cmp_lt(VALUE a, VALUE b) { return RB_BOOL(cmp_get(a, b) < 0); }
static VALUE cmp_le(VALUE a, VALUE b) { return RB_BOOL(cmp_get(a, b) <= 0); }
static VALUE cmp_between(VALUE x, VALUE a, VALUE b) { return RB_BOOL(cmp_get(x, a) >= 0 && cmp_get(x, b) <= 0); }
static VALUE cmp_clamp(VALUE x, VALUE a, VALUE b) {
    if (cmp_get(a, b) > 0) rb_raise(rb_eArgError, "min argument must be smaller than max argument");
    if (cmp_get(x, a) < 0) return a;
    if (cmp_get(x, b) > 0) return b;
    return x;
}

/* ------------------------------------------------------------------ métodos de Object/Kernel */
static VALUE obj_class_m(VALUE o) { return rb_obj_class(o); }
static VALUE obj_singleton_class_m(VALUE o) { return rb_singleton_class(o); }
static VALUE obj_freeze_m(VALUE o) { return rb_obj_freeze(o); }
static VALUE obj_nil_p(VALUE o) { (void)o; return Qfalse; }
static VALUE obj_itself(VALUE o) { return o; }
static VALUE obj_is_a(VALUE o, VALUE c) { return rb_obj_is_kind_of(o, c); }
static VALUE obj_instance_of(VALUE o, VALUE c) { return rb_obj_is_instance_of(o, c); }
static ID check_ivname(VALUE name) {
    ID id = rb_to_id(name);
    if (!rb_is_instance_id(id)) rb_name_error(id, "`%s' is not allowed as an instance variable name", rb_id2name(id));
    return id;
}
static VALUE obj_ivar_get(VALUE o, VALUE n) { return rb13_ivar_lookup(o, check_ivname(n), Qnil); }
static VALUE obj_ivar_set(VALUE o, VALUE n, VALUE v) { return rb_ivar_set(o, check_ivname(n), v); }
static VALUE obj_ivar_defined(VALUE o, VALUE n) { return rb_ivar_defined(o, check_ivname(n)); }
VALUE rb_obj_remove_instance_variable(VALUE obj, VALUE name);
static VALUE obj_respond_to_m(int argc, const VALUE *argv, VALUE o) {
    rb13_check_arity(argc, 1, 2);
    ID id = rb_check_id((volatile VALUE *)&argv[0]);
    int priv = argc > 1 && RTEST(argv[1]);
    if (!id) {
        VALUE dc;
        rb_me_t *rtm = rb13_method_entry(rb13_class_of(o), rb13_id_respond_to_missing, &dc);
        if (rtm && !rtm->basic) {
            VALUE a[2] = {rb_to_symbol(argv[0]), RB_BOOL(priv)};
            return RB_BOOL(RTEST(rb13_call_me(o, rb13_id_respond_to_missing, rtm, dc, 2, a, NULL)));
        }
        return Qfalse;
    }
    rb_me_t *me = rb13_method_entry(rb13_class_of(o), id, NULL);
    if (me && me->type != ME_NOTIMPL) return RB_BOOL(priv || me->vis == VIS_PUBLIC);
    if (me) return Qfalse;
    VALUE dc;
    rb_me_t *rtm = rb13_method_entry(rb13_class_of(o), rb13_id_respond_to_missing, &dc);
    VALUE a[2] = {rb_id2sym(id), RB_BOOL(priv)};
    return RB_BOOL(RTEST(rb13_call_me(o, rb13_id_respond_to_missing, rtm, dc, 2, a, NULL)));
}
static VALUE obj_rtm(VALUE o, VALUE s, VALUE p) { (void)o; (void)s; (void)p; return Qfalse; }
VALUE rb_to_symbol(VALUE v);
static VALUE obj_send(int argc, const VALUE *argv, VALUE o) {
    if (argc < 1) rb_raise(rb_eArgError, "no method name given");
    return rb13_call(o, rb_to_id(argv[0]), argc - 1, argv + 1, rb13_cur_block(), CALL_FCALL);
}
static VALUE obj_public_send(int argc, const VALUE *argv, VALUE o) {
    if (argc < 1) rb_raise(rb_eArgError, "no method name given");
    return rb13_call(o, rb_to_id(argv[0]), argc - 1, argv + 1, rb13_cur_block(), CALL_PUBLIC);
}
static VALUE obj_tap(VALUE o) { rb_yield(o); return o; }
static VALUE obj_then(VALUE o) {
    RETURN_ENUMERATOR(o, 0, NULL);
    return rb_yield(o);
}
static VALUE obj_extend(int argc, const VALUE *argv, VALUE o) {
    if (argc == 0) rb_error_arity(0, 1, -1);
    for (int i = argc - 1; i >= 0; i--) {
        if (SPECIAL_CONST_P(argv[i]) || BUILTIN_TYPE(argv[i]) != T_MODULE) rb13_typeerr(argv[i], "Module");
        rb_funcall(argv[i], rb_intern("extend_object"), 1, o);
        rb_funcall(argv[i], rb13_id_extended, 1, o);
    }
    return o;
}
static VALUE mod_extend_object(VALUE m, VALUE o) { rb_extend_object(o, m); return o; }
static int is_origin_iclass(VALUE k);
static void method_names(VALUE klass, VALUE ary, int recur, int (*pred)(int vis), VALUE stop) {
    st_table *seen = st_init_numtable();
    for (VALUE k = klass; k && k != stop; k = RCLASS_SUPER_RAW(k)) {
        rclass_ext *x = RCLASS_EXT(k);
        if (x && x->m_tbl) {
            st_data_t id, v;
            st_index_t i = 0;
            while (rb13_st_next(x->m_tbl, &i, &id, &v)) {
                if (st_lookup(seen, id, NULL)) continue;
                st_insert(seen, id, 1);
                rb_me_t *me = (rb_me_t *)v;
                if (me->type == ME_UNDEF) continue;
                if (pred(me->vis)) rb_ary_push(ary, rb_id2sym((ID)id));
            }
        }
        if (!recur && BUILTIN_TYPE(k) != T_ICLASS && !(RCLASS_EXT(k) && RCLASS_EXT(k)->origin)) {
            if (!is_origin_iclass(k)) break;
        }
    }
    st_free_table(seen);
}
static int is_origin_iclass(VALUE k) { return BUILTIN_TYPE(k) == T_ICLASS && (RBASIC(k)->flags & RCLASS_ORIGIN_FLAG); }
static int vis_pubprot(int v) { return v == VIS_PUBLIC || v == VIS_PROTECTED; }
static int vis_pub(int v) { return v == VIS_PUBLIC; }
static int vis_priv(int v) { return v == VIS_PRIVATE; }
static int vis_prot(int v) { return v == VIS_PROTECTED; }
static VALUE ins_methods(int argc, const VALUE *argv, VALUE mod, int (*pred)(int)) {
    rb13_check_arity(argc, 0, 1);
    int recur = argc == 0 || RTEST(argv[0]);
    VALUE a = rb_ary_new();
    method_names(mod, a, recur, pred, 0);
    return a;
}
VALUE rb_class_instance_methods(int argc, const VALUE *argv, VALUE mod) { return ins_methods(argc, argv, mod, vis_pubprot); }
VALUE rb_class_public_instance_methods(int argc, const VALUE *argv, VALUE mod) { return ins_methods(argc, argv, mod, vis_pub); }
VALUE rb_class_private_instance_methods(int argc, const VALUE *argv, VALUE mod) { return ins_methods(argc, argv, mod, vis_priv); }
VALUE rb_class_protected_instance_methods(int argc, const VALUE *argv, VALUE mod) { return ins_methods(argc, argv, mod, vis_prot); }
VALUE rb_obj_singleton_methods(int argc, const VALUE *argv, VALUE obj) {
    rb13_check_arity(argc, 0, 1);
    int recur = argc == 0 || RTEST(argv[0]);
    VALUE a = rb_ary_new();
    VALUE k = rb13_class_of(obj);
    if (!SPECIAL_CONST_P(obj) && (RBASIC(k)->flags & FL_SINGLETON)) {
        VALUE stop = rb_class_real(k);
        st_table *seen = st_init_numtable();
        for (VALUE c = k; c && c != stop; c = RCLASS_SUPER_RAW(c)) {
            if (!recur && c != k && BUILTIN_TYPE(c) != T_ICLASS) break;
            if (!recur && BUILTIN_TYPE(c) == T_ICLASS) continue;
            rclass_ext *x = RCLASS_EXT(c);
            if (!x || !x->m_tbl) continue;
            st_data_t id, v;
            st_index_t i = 0;
            while (rb13_st_next(x->m_tbl, &i, &id, &v)) {
                rb_me_t *me = (rb_me_t *)v;
                if (st_lookup(seen, id, NULL)) continue;
                st_insert(seen, id, 1);
                if (me->type != ME_UNDEF && me->vis != VIS_PRIVATE) rb_ary_push(a, rb_id2sym((ID)id));
            }
        }
        st_free_table(seen);
    }
    return a;
}
static VALUE obj_methods(int argc, const VALUE *argv, VALUE obj) {
    rb13_check_arity(argc, 0, 1);
    if (argc > 0 && !RTEST(argv[0])) return rb_obj_singleton_methods(argc, argv, obj);
    VALUE a = rb_ary_new();
    method_names(rb13_class_of(obj), a, 1, vis_pubprot, 0);
    return a;
}
static VALUE obj_private_methods(int argc, const VALUE *argv, VALUE obj) { return ins_methods(argc, argv, rb13_class_of(obj), vis_priv); }
static VALUE obj_public_methods(int argc, const VALUE *argv, VALUE obj) { return ins_methods(argc, argv, rb13_class_of(obj), vis_pub); }
static VALUE obj_protected_methods(int argc, const VALUE *argv, VALUE obj) { return ins_methods(argc, argv, rb13_class_of(obj), vis_prot); }
static VALUE f_block_given(VALUE self) {
    (void)self;
    rb13_frame_t *f = rb13_th->cfp ? rb13_th->cfp->prev : NULL;
    while (f && (f->flags & FR_BLOCK) && !(f->flags & FR_CFUNC)) f = f->prev;
    return RB_BOOL(f && f->blk);
}
static VALUE f_raise(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    VALUE cause = Qundef;
    if (argc > 0) {
        VALUE h = rb_check_hash_type(argv[argc - 1]);
        if (!NIL_P(h)) {
            VALUE c = rb_hash_lookup2(h, rb_id2sym(rb13_id_cause), Qundef);
            if (c != Qundef && rb_hash_size_num(h) == 1) { cause = c; argc--; }
        }
    }
    VALUE exc;
    if (argc == 0) {
        exc = rb13_th->errinfo;
        if (NIL_P(exc)) exc = rb_exc_new_cstr(rb_eRuntimeError, "unhandled exception");
    } else exc = rb13_make_exception(argc, argv);
    if (cause != Qundef && !OBJ_FROZEN(exc)) rb_ivar_set(exc, rb13_id_cause, cause);
    /* o quadro do próprio raise não entra no backtrace (o rb_raise_jump do CRuby tira o quadro antes) */
    if (!SPECIAL_CONST_P(exc) && !OBJ_FROZEN(exc) && NIL_P(rb13_ivar_lookup(exc, rb13_id_bt, Qnil)) &&
        rb13_th->cfp && (rb13_th->cfp->flags & FR_CFUNC))
        rb_ivar_set(exc, rb13_id_bt, rb13_backtrace_ary(1));
    rb_exc_raise(exc);
}
static VALUE loop_i(VALUE d) { (void)d; for (;;) rb_yield_values2(0, NULL); return Qnil; }
static VALUE loop_stop(VALUE d, VALUE exc) { (void)d; return rb_attr_get(exc, rb13_id_result); }
static VALUE f_loop(VALUE self) {
    RETURN_ENUMERATOR(self, 0, NULL);
    return rb_rescue2(loop_i, Qnil, loop_stop, Qnil, rb_eStopIteration, (VALUE)0);
}
static VALUE catch_i(VALUE tag, VALUE d, int argc, const VALUE *argv, VALUE b) {
    (void)d; (void)argc; (void)argv; (void)b;
    return rb_yield(tag);
}
static VALUE f_catch(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 0, 1);
    VALUE tag = argc ? argv[0] : rb_obj_alloc(rb_cObject);
    return rb_catch_obj(tag, catch_i, Qnil);
}
static VALUE f_throw(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 1, 2);
    rb_throw_obj(argv[0], argc > 1 ? argv[1] : Qnil);
}
static VALUE f_proc(VALUE self) { (void)self; return rb_block_proc(); }
static VALUE f_lambda(VALUE self) { (void)self; return rb_block_lambda(); }
static VALUE f_caller(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 0, 2);
    long lev = argc > 0 ? NUM2LONG(argv[0]) : 1;
    VALUE bt = rb13_backtrace_ary(1);
    VALUE r = rb_ary_subseq(bt, lev, argc > 1 ? NUM2LONG(argv[1]) : RARRAY_LEN(bt));
    return NIL_P(r) ? Qnil : r;
}
static VALUE f_frozen_p(VALUE o) { return rb_obj_frozen_p(o); }
static VALUE obj_define_singleton_method(int argc, const VALUE *argv, VALUE o);
static VALUE obj_instance_variables_m(VALUE o) { return rb_obj_instance_variables(o); }
static VALUE obj_remove_iv(VALUE o, VALUE n) { return rb_obj_remove_instance_variable(o, n); }
static VALUE obj_display(int argc, const VALUE *argv, VALUE o) {
    rb13_check_arity(argc, 0, 1);
    VALUE out = argc ? argv[0] : rb_stdout;
    rb_funcall(out, rb13_id_write, 1, o);
    return Qnil;
}
static VALUE obj_enum_for(int argc, const VALUE *argv, VALUE o) {
    ID m = argc > 0 ? rb_to_id(argv[0]) : rb13_id_each;
    return rb13_enumeratorize(o, m, argc > 0 ? argc - 1 : 0, argv + (argc > 0));
}

/* ------------------------------------------------------------------ Method / UnboundMethod */
typedef struct { VALUE recv, klass, owner; ID mid; rb_me_t *me; VALUE defc; int unbound; } rb13_method_t;
static void method_mark(void *p) {
    rb13_method_t *m = p;
    rb_gc_mark(m->recv); rb_gc_mark(m->klass); rb_gc_mark(m->owner); rb_gc_mark(m->defc);
}
static size_t method_size(const void *p) { (void)p; return sizeof(rb13_method_t); }
static const rb_data_type_t method_type = {"method", {method_mark, RUBY_DEFAULT_FREE, method_size, {0, 0}}, NULL, NULL, 0};
VALUE rb_obj_is_method(VALUE v) { return RB_BOOL(rb_typeddata_is_kind_of(v, &method_type)); }
static rb13_method_t *method_ptr(VALUE m) { return rb_check_typeddata(m, &method_type); }
static VALUE method_new_from(VALUE recv, VALUE klass, ID mid, int unbound, int scope_check) {
    VALUE dc;
    rb_me_t *me = rb13_method_entry(klass, mid, &dc);
    if (!me) {
        /* respond_to_missing? cria um método que vai ao method_missing */
        if (!unbound) {
            VALUE a[2] = {rb_id2sym(mid), Qtrue};
            VALUE dc2;
            rb_me_t *rtm = rb13_method_entry(rb13_class_of(recv), rb13_id_respond_to_missing, &dc2);
            if (rtm && RTEST(rb13_call_me(recv, rb13_id_respond_to_missing, rtm, dc2, 2, a, NULL))) {
                me = calloc(1, sizeof *me);
                me->type = ME_MISSING;
                me->name = me->orig_name = mid;
                me->owner = klass;
                me->proc = Qnil;
                dc = klass;
            }
        }
        if (!me) {
            if (unbound || SPECIAL_CONST_P(klass) == 0)
                rb_name_error(mid, "undefined method `%s' for %s `%s'", rb_id2name(mid),
                              unbound ? (BUILTIN_TYPE(klass) == T_MODULE ? "module" : "class") : "class",
                              RSTRING_PTR(rb_class_path(unbound ? klass : rb_class_real(klass))));
        }
    }
    (void)scope_check;
    rb13_method_t *m = ruby_xcalloc(1, sizeof *m);
    m->recv = unbound ? Qundef : recv;
    m->klass = klass;
    m->owner = me->owner;
    m->mid = mid;
    m->me = me;
    m->defc = dc;
    m->unbound = unbound;
    return rb_data_typed_object_wrap(unbound ? rb_cUnboundMethod : rb_cMethod, m, &method_type);
}
VALUE rb13_method_new(VALUE recv, ID mid, int unbound) {
    return method_new_from(recv, unbound ? recv : rb13_class_of(recv), mid, unbound, 0);
}
VALUE rb_obj_method(VALUE obj, VALUE name) { return method_new_from(obj, rb13_class_of(obj), rb_to_id(name), 0, 0); }
static VALUE obj_public_method(VALUE obj, VALUE name) {
    ID id = rb_to_id(name);
    rb_me_t *me = rb13_method_entry(rb13_class_of(obj), id, NULL);
    if (me && me->vis != VIS_PUBLIC)
        rb_name_error(id, "undefined method `%s' for class `%s'", rb_id2name(id), rb_obj_classname(obj));
    return method_new_from(obj, rb13_class_of(obj), id, 0, 1);
}
static VALUE obj_singleton_method(VALUE obj, VALUE name) {
    ID id = rb_to_id(name);
    VALUE k = rb13_class_of(obj);
    st_data_t v;
    if (SPECIAL_CONST_P(obj) || !(RBASIC(k)->flags & FL_SINGLETON) || !RCLASS_EXT(k)->m_tbl ||
        !st_lookup(RCLASS_EXT(k)->m_tbl, (st_data_t)id, &v))
        rb_name_error(id, "undefined singleton method `%s' for %s", rb_id2name(id), RSTRING_PTR(rb_inspect(obj)));
    return method_new_from(obj, k, id, 0, 0);
}
static VALUE mod_instance_method(VALUE mod, VALUE name) { return method_new_from(mod, mod, rb_to_id(name), 1, 0); }
static VALUE mod_public_instance_method(VALUE mod, VALUE name) {
    ID id = rb_to_id(name);
    rb_me_t *me = rb13_method_entry(mod, id, NULL);
    if (me && me->vis != VIS_PUBLIC)
        rb_name_error(id, "method `%s' for %s `%s' is %s", rb_id2name(id), BUILTIN_TYPE(mod) == T_MODULE ? "module" : "class",
                      RSTRING_PTR(rb_class_path(mod)), me->vis == VIS_PRIVATE ? "private" : "protected");
    return method_new_from(mod, mod, id, 1, 0);
}
VALUE rb_method_call_with_block(int argc, const VALUE *argv, VALUE method, VALUE passed) {
    rb13_method_t *m = method_ptr(method);
    if (m->unbound) rb_raise(rb_eTypeError, "can't call unbound method; bind first");
    rb13_block_t b, *bp = NULL;
    if (!NIL_P(passed)) { memset(&b, 0, sizeof b); b.kind = BLK_PROC; b.proc = passed; b.break_tag = Qnil; bp = &b; }
    if (m->me->type == ME_MISSING) {
        VALUE *a = alloca(sizeof(VALUE) * (size_t)(argc + 1));
        a[0] = rb_id2sym(m->mid);
        memcpy(a + 1, argv, sizeof(VALUE) * (size_t)argc);
        return rb13_call(m->recv, rb13_id_method_missing, argc + 1, a, bp, CALL_FCALL);
    }
    return rb13_call_me(m->recv, m->mid, m->me, m->defc, argc, argv, bp);
}
VALUE rb_method_call(int argc, const VALUE *argv, VALUE method) {
    rb13_block_t *b = rb13_cur_block();
    VALUE p = b ? rb13_proc_new_from_block(b, b->kind == BLK_PROC ? -1 : 0) : Qnil;
    return rb_method_call_with_block(argc, argv, method, p);
}
static long me_arity(rb_me_t *me) {
    switch (me->type) {
    case ME_CFUNC: return me->argc < 0 ? -1 : me->argc;
    case ME_ATTRR: return 0;
    case ME_ATTRW: return 1;
    case ME_ISEQ: {
        int req, opt, rest, post, kw;
        return rb13_node_arity(me->def, &req, &opt, &rest, &post, &kw);
    }
    case ME_BMETHOD: {
        rb13_block_t *b = rb13_proc_block(me->proc);
        if (b->kind == BLK_NODE) {
            int req, opt, rest, post, kw;
            return rb13_node_arity(b->node, &req, &opt, &rest, &post, &kw);
        }
        return -1;
    }
    default: return -1;
    }
}
int rb_mod_method_arity(VALUE mod, ID id) {
    rb_me_t *me = rb13_method_entry(mod, id, NULL);
    if (!me) return 0;
    return (int)me_arity(me);
}
int rb_obj_method_arity(VALUE obj, ID id) { return rb_mod_method_arity(rb13_class_of(obj), id); }
static VALUE method_arity_m(VALUE m) { return INT2FIX(me_arity(method_ptr(m)->me)); }
static VALUE method_name_m(VALUE m) { return rb_id2sym(method_ptr(m)->mid); }
static VALUE method_owner_m(VALUE m) { return method_ptr(m)->owner; }
static VALUE method_receiver_m(VALUE m) { return method_ptr(m)->recv; }
static VALUE method_original_name(VALUE m) { return rb_id2sym(method_ptr(m)->me->orig_name); }
static VALUE method_unbind(VALUE m) {
    rb13_method_t *x = method_ptr(m), *y = ruby_xcalloc(1, sizeof *y);
    *y = *x;
    y->recv = Qundef;
    y->unbound = 1;
    return rb_data_typed_object_wrap(rb_cUnboundMethod, y, &method_type);
}
static VALUE umethod_bind(VALUE m, VALUE recv) {
    rb13_method_t *x = method_ptr(m);
    VALUE ow = x->owner;
    if (BUILTIN_TYPE(ow) != T_MODULE && !RTEST(rb_obj_is_kind_of(recv, ow))) {
        if (RBASIC(ow)->flags & FL_SINGLETON) rb_raise(rb_eTypeError, "singleton method called for a different object");
        rb_raise(rb_eTypeError, "bind argument must be an instance of %s", rb_class2name(ow));
    }
    rb13_method_t *y = ruby_xcalloc(1, sizeof *y);
    *y = *x;
    y->recv = recv;
    y->unbound = 0;
    return rb_data_typed_object_wrap(rb_cMethod, y, &method_type);
}
static VALUE method_call_m(int argc, const VALUE *argv, VALUE m) { return rb_method_call(argc, argv, m); }
static VALUE method_to_proc_call(VALUE y, VALUE m, int argc, const VALUE *argv, VALUE blk) {
    (void)y;
    return rb_method_call_with_block(argc, argv, m, blk);
}
static VALUE method_to_proc(VALUE m) {
    VALUE p = rb_proc_new(method_to_proc_call, m);
    rb13_block_t *b = rb13_proc_block(p);
    b->lambda = 1;
    ((void)b);
    rb13_proc_set_method(p, m);
    extern void rb13_proc_set_lambda(VALUE p, int l);
    rb13_proc_set_lambda(p, 1);
    return p;
}
static VALUE method_inspect(VALUE m) {
    rb13_method_t *x = method_ptr(m);
    VALUE s = rb_sprintf("#<%s: ", rb_obj_classname(m));
    if (x->unbound) rb_str_append(s, rb_class_path(x->owner));
    else {
        VALUE k = rb13_class_of(x->recv);
        if (!SPECIAL_CONST_P(x->recv) && (RBASIC(k)->flags & FL_SINGLETON) && x->owner == k) {
            rb_str_append(s, rb_inspect(x->recv));
            rb_str_cat(s, ".", 1);
            rb_str_append(s, rb_id2str(x->mid));
            rb_str_cat(s, ">", 1);
            return s;
        }
        rb_str_append(s, rb_class_path(rb_class_real(k)));
        if (rb_class_real(k) != x->owner) {
            rb_str_cat(s, "(", 1);
            rb_str_append(s, rb_class_path(x->owner));
            rb_str_cat(s, ")", 1);
        }
    }
    rb_str_cat(s, "#", 1);
    rb_str_append(s, rb_id2str(x->mid));
    rb_str_cat(s, ">", 1);
    return s;
}
static VALUE method_eq(VALUE a, VALUE b) {
    if (!RTEST(rb_obj_is_method(b)) || rb_obj_class(a) != rb_obj_class(b)) return Qfalse;
    rb13_method_t *x = method_ptr(a), *y = method_ptr(b);
    return RB_BOOL(x->recv == y->recv && x->owner == y->owner && x->me->def == y->me->def && x->me->func == y->me->func &&
                   x->me->type == y->me->type && x->me->orig_name == y->me->orig_name);
}
static VALUE method_super_method(VALUE m) {
    rb13_method_t *x = method_ptr(m);
    VALUE dc;
    rb_me_t *me = rb13_super_entry(x->unbound ? x->klass : rb13_class_of(x->recv), x->defc, x->me->orig_name, &dc);
    if (!me) return Qnil;
    rb13_method_t *y = ruby_xcalloc(1, sizeof *y);
    *y = *x;
    y->me = me;
    y->defc = dc;
    y->owner = me->owner;
    return rb_data_typed_object_wrap(rb_obj_class(m), y, &method_type);
}
static VALUE method_source_location(VALUE m) {
    rb13_method_t *x = method_ptr(m);
    extern VALUE rb13_node_location(struct rnode *n);
    if (x->me->type == ME_ISEQ) return rb13_node_location(x->me->def);
    return Qnil;
}
static VALUE method_parameters(VALUE m) {
    rb13_method_t *x = method_ptr(m);
    extern VALUE rb13_node_parameters(struct rnode *n, int lambda);
    if (x->me->type == ME_ISEQ) return rb13_node_parameters(x->me->def, 1);
    if (x->me->type == ME_ATTRW) return rb_ary_new_from_args(1, rb_ary_new_from_args(1, rb_id2sym(rb_intern("req"))));
    if (x->me->type == ME_CFUNC && x->me->argc >= 0) {
        VALUE a = rb_ary_new();
        for (int i = 0; i < x->me->argc; i++) rb_ary_push(a, rb_ary_new_from_args(1, rb_id2sym(rb_intern("req"))));
        return a;
    }
    if (x->me->type == ME_ATTRR) return rb_ary_new();
    return rb_ary_new_from_args(1, rb_ary_new_from_args(1, rb_id2sym(rb_intern("rest"))));
}

/* define_method */
static VALUE define_method_with(VALUE mod, ID id, VALUE body, int vis) {
    if (RTEST(rb_obj_is_method(body))) {
        rb13_method_t *m = method_ptr(body);
        VALUE ow = m->owner;
        if (BUILTIN_TYPE(ow) != T_MODULE && !RTEST(rb_class_inherited_p(mod, ow)) && mod != ow) {
            if (RBASIC(ow)->flags & FL_SINGLETON) rb_raise(rb_eTypeError, "can't bind singleton method to a different class");
            rb_raise(rb_eTypeError, "bind argument must be a subclass of %s", rb_class2name(ow));
        }
        rb_me_t *me = rb13_add_method(mod, id, m->me->type, vis);
        VALUE keep = me->owner;
        *me = *m->me;
        me->name = id;
        me->vis = vis;
        me->basic = 0;
        if (m->me->type == ME_CFUNC || m->me->type == ME_ATTRR || m->me->type == ME_ATTRW) me->owner = keep;
        return rb_id2sym(id);
    }
    if (!RTEST(rb_obj_is_proc(body)))
        rb_raise(rb_eTypeError, "wrong argument type %s (expected Proc/Method)", rb_obj_classname(body));
    rb_me_t *me = rb13_add_method(mod, id, ME_BMETHOD, vis);
    me->proc = body;
    rb_gc_register_mark_object(body);
    return rb_id2sym(id);
}
static int current_visi(VALUE mod) {
    rb13_frame_t *f = rb13_th->cfp;
    while (f && (f->flags & FR_CFUNC)) f = f->prev;
    if (f && (f->flags & FR_CLASS) && f->self == mod) return f->visi == VIS_MODFUNC ? VIS_PRIVATE : f->visi;
    return VIS_PUBLIC;
}
static VALUE mod_define_method(int argc, const VALUE *argv, VALUE mod) {
    rb13_check_arity(argc, 1, 2);
    ID id = rb_to_id(argv[0]);
    VALUE body = argc > 1 ? argv[1] : (rb_block_given_p() ? rb_block_lambda() : Qnil);
    if (NIL_P(body)) rb_raise(rb_eArgError, "tried to create Proc object without a block");
    if (argc == 1) {
        /* o bloco vira lambda, como no Ruby */
        extern void rb13_proc_set_lambda(VALUE p, int l);
        VALUE p = rb13_proc_new_from_block(rb13_proc_block(body), 1);
        rb13_proc_set_lambda(p, 1);
        body = p;
    }
    return define_method_with(mod, id, body, current_visi(mod));
}
static VALUE obj_define_singleton_method(int argc, const VALUE *argv, VALUE o) {
    VALUE k = rb_singleton_class(o);
    rb13_check_arity(argc, 1, 2);
    ID id = rb_to_id(argv[0]);
    VALUE body = argc > 1 ? argv[1] : (rb_block_given_p() ? rb_block_lambda() : Qnil);
    if (NIL_P(body)) rb_raise(rb_eArgError, "tried to create Proc object without a block");
    return define_method_with(k, id, body, VIS_PUBLIC);
}

/* ------------------------------------------------------------------ Module */
static VALUE mod_to_s(VALUE mod) {
    if (RBASIC(mod)->flags & FL_SINGLETON) return rb_class_path(mod);
    return rb_class_path(mod);
}
static VALUE mod_name_m(VALUE mod) { return rb_mod_name(mod); }
static VALUE mod_eqq(VALUE mod, VALUE o) { return rb_obj_is_kind_of(o, mod); }
static VALUE mod_le(VALUE a, VALUE b) { return rb_class_inherited_p(a, b); }
static VALUE mod_lt(VALUE a, VALUE b) { return a == b ? Qfalse : rb_class_inherited_p(a, b); }
static VALUE mod_ge(VALUE a, VALUE b) {
    if (SPECIAL_CONST_P(b) || (BUILTIN_TYPE(b) != T_CLASS && BUILTIN_TYPE(b) != T_MODULE)) rb_raise(rb_eTypeError, "compared with non class/module");
    return rb_class_inherited_p(b, a);
}
static VALUE mod_gt(VALUE a, VALUE b) { return a == b ? Qfalse : mod_ge(a, b); }
static VALUE mod_cmp(VALUE a, VALUE b) {
    if (a == b) return INT2FIX(0);
    if (SPECIAL_CONST_P(b) || (BUILTIN_TYPE(b) != T_CLASS && BUILTIN_TYPE(b) != T_MODULE)) return Qnil;
    VALUE c = rb_class_inherited_p(a, b);
    if (NIL_P(c)) return Qnil;
    return RTEST(c) ? INT2FIX(-1) : INT2FIX(1);
}
static VALUE mod_ancestors_m(VALUE m) { return rb_mod_ancestors(m); }
static VALUE mod_included_modules_m(VALUE m) { return rb_mod_included_modules(m); }
VALUE rb_mod_included_modules(VALUE mod);
static VALUE mod_include_p_m(VALUE m, VALUE x) { return rb_mod_include_p(m, x); }
static VALUE mod_append_features(VALUE m, VALUE k) { rb_include_module(k, m); return m; }
static VALUE mod_prepend_features(VALUE m, VALUE k) { rb_prepend_module(k, m); return m; }
static VALUE mod_include(int argc, const VALUE *argv, VALUE m) {
    if (argc == 0) rb_error_arity(0, 1, -1);
    for (int i = 0; i < argc; i++) if (SPECIAL_CONST_P(argv[i]) || BUILTIN_TYPE(argv[i]) != T_MODULE) rb13_typeerr(argv[i], "Module");
    for (int i = argc - 1; i >= 0; i--) {
        rb_funcall(argv[i], rb_intern("append_features"), 1, m);
        rb_funcall(argv[i], rb13_id_included, 1, m);
    }
    return m;
}
static VALUE mod_prepend(int argc, const VALUE *argv, VALUE m) {
    if (argc == 0) rb_error_arity(0, 1, -1);
    for (int i = 0; i < argc; i++) if (SPECIAL_CONST_P(argv[i]) || BUILTIN_TYPE(argv[i]) != T_MODULE) rb13_typeerr(argv[i], "Module");
    for (int i = argc - 1; i >= 0; i--) {
        rb_funcall(argv[i], rb_intern("prepend_features"), 1, m);
        rb_funcall(argv[i], rb13_id_prepended, 1, m);
    }
    return m;
}
static VALUE mod_hook_noop(VALUE m, VALUE x) { (void)x; (void)m; return Qnil; }
static VALUE mod_attr_common(int argc, const VALUE *argv, VALUE m, int r, int w) {
    VALUE res = rb_ary_new();
    for (int i = 0; i < argc; i++) {
        ID id = rb_to_id(argv[i]);
        rb_attr(m, id, r, w, 1);
        if (r) rb_ary_push(res, rb_id2sym(id));
        if (w) rb_ary_push(res, rb_id2sym(rb_id_attrset(id)));
    }
    return Qnil;
}
void rb_attr(VALUE klass, ID id, int read, int write, int ex);
static VALUE mod_attr_reader(int argc, const VALUE *argv, VALUE m) { return mod_attr_common(argc, argv, m, 1, 0); }
static VALUE mod_attr_writer(int argc, const VALUE *argv, VALUE m) { return mod_attr_common(argc, argv, m, 0, 1); }
static VALUE mod_attr_accessor(int argc, const VALUE *argv, VALUE m) { return mod_attr_common(argc, argv, m, 1, 1); }
static VALUE mod_attr(int argc, const VALUE *argv, VALUE m) {
    if (argc == 2 && (argv[1] == Qtrue || argv[1] == Qfalse)) {
        rb_warning("optional boolean argument is obsoleted");
        rb_attr(m, rb_to_id(argv[0]), 1, RTEST(argv[1]), 1);
        return Qnil;
    }
    return mod_attr_common(argc, argv, m, 1, 0);
}
static void set_vis(VALUE m, int argc, const VALUE *argv, int vis) {
    for (int i = 0; i < argc; i++) {
        VALUE names = ARRAY_P(argv[i]) ? argv[i] : Qnil;
        long n = NIL_P(names) ? 1 : RARRAY_LEN(names);
        for (long j = 0; j < n; j++) {
            ID id = rb_to_id(NIL_P(names) ? argv[i] : RARRAY_AREF(names, j));
            VALUE dc;
            rb_me_t *me = rb13_method_entry(m, id, &dc);
            if (!me && BUILTIN_TYPE(m) == T_MODULE) me = rb13_method_entry(rb_cObject, id, &dc);
            if (!me)
                rb_name_error(id, "undefined method `%s' for %s `%s'", rb_id2name(id),
                              BUILTIN_TYPE(m) == T_MODULE ? "module" : "class", RSTRING_PTR(rb_class_path(m)));
            if (me->vis == vis) continue;
            if (dc == rb13_method_target(m)) { me->vis = vis; extern void rb_clear_method_cache_by_class(VALUE); rb_clear_method_cache_by_class(m); }
            else {
                rb_me_t *nm = rb13_add_method(m, id, me->type, vis);
                if (me->type == ME_CFUNC || me->type == ME_ISEQ || me->type == ME_BMETHOD || me->type == ME_ATTRR || me->type == ME_ATTRW) {
                    VALUE ow = nm->owner;
                    *nm = *me;
                    nm->vis = vis;
                    nm->owner = me->type == ME_ISEQ || me->type == ME_BMETHOD ? me->owner : ow;
                    nm->basic = 0;
                }
            }
        }
    }
}
static VALUE set_default_visi(VALUE m, int vis) {
    rb13_frame_t *f = rb13_th->cfp;
    while (f && (f->flags & FR_CFUNC)) f = f->prev;
    if (f) f->visi = vis;
    (void)m;
    return Qnil;
}
static VALUE mod_public(int argc, const VALUE *argv, VALUE m) {
    if (argc == 0) return set_default_visi(m, VIS_PUBLIC);
    set_vis(m, argc, argv, VIS_PUBLIC);
    return argc == 1 ? argv[0] : rb_ary_new_from_values(argc, argv);
}
static VALUE mod_private(int argc, const VALUE *argv, VALUE m) {
    if (argc == 0) return set_default_visi(m, VIS_PRIVATE);
    set_vis(m, argc, argv, VIS_PRIVATE);
    return argc == 1 ? argv[0] : rb_ary_new_from_values(argc, argv);
}
static VALUE mod_protected(int argc, const VALUE *argv, VALUE m) {
    if (argc == 0) return set_default_visi(m, VIS_PROTECTED);
    set_vis(m, argc, argv, VIS_PROTECTED);
    return argc == 1 ? argv[0] : rb_ary_new_from_values(argc, argv);
}
static VALUE mod_module_function(int argc, const VALUE *argv, VALUE m) {
    if (BUILTIN_TYPE(m) != T_MODULE) rb_raise(rb_eTypeError, "module_function must be called for modules");
    if (argc == 0) return set_default_visi(m, VIS_MODFUNC);
    set_vis(m, argc, argv, VIS_PRIVATE);
    VALUE s = rb_singleton_class(m);
    for (int i = 0; i < argc; i++) {
        ID id = rb_to_id(argv[i]);
        VALUE dc;
        rb_me_t *me = rb13_method_entry(m, id, &dc);
        rb_me_t *nm = rb13_add_method(s, id, me->type, VIS_PUBLIC);
        VALUE ow = nm->owner;
        *nm = *me;
        nm->vis = VIS_PUBLIC;
        if (me->type != ME_ISEQ) nm->owner = ow;
    }
    return argc == 1 ? argv[0] : rb_ary_new_from_values(argc, argv);
}
static VALUE mod_private_class_method(int argc, const VALUE *argv, VALUE m) {
    set_vis(rb_singleton_class(m), argc, argv, VIS_PRIVATE);
    return Qnil;
}
static VALUE mod_public_class_method(int argc, const VALUE *argv, VALUE m) {
    set_vis(rb_singleton_class(m), argc, argv, VIS_PUBLIC);
    return Qnil;
}
static VALUE mod_method_defined(int argc, const VALUE *argv, VALUE m) {
    rb13_check_arity(argc, 1, 2);
    rb_me_t *me = rb13_method_entry(m, rb_to_id(argv[0]), NULL);
    return RB_BOOL(me && me->vis != VIS_PRIVATE);
}
static VALUE vis_defined(VALUE m, VALUE n, int vis) {
    rb_me_t *me = rb13_method_entry(m, rb_to_id(n), NULL);
    return RB_BOOL(me && me->vis == vis);
}
static VALUE mod_public_method_defined(VALUE m, VALUE n) { return vis_defined(m, n, VIS_PUBLIC); }
static VALUE mod_private_method_defined(VALUE m, VALUE n) { return vis_defined(m, n, VIS_PRIVATE); }
static VALUE mod_protected_method_defined(VALUE m, VALUE n) { return vis_defined(m, n, VIS_PROTECTED); }
static VALUE mod_alias_method(VALUE m, VALUE a, VALUE b) { rb_alias(m, rb_to_id(a), rb_to_id(b)); return m; }
void rb_alias(VALUE klass, ID alias, ID orig);
static VALUE mod_remove_method(int argc, const VALUE *argv, VALUE m) {
    for (int i = 0; i < argc; i++) rb_remove_method_id(m, rb_to_id(argv[i]));
    return m;
}
void rb_remove_method_id(VALUE klass, ID mid);
static VALUE mod_undef_method(int argc, const VALUE *argv, VALUE m) {
    for (int i = 0; i < argc; i++) rb_undef(m, rb_to_id(argv[i]));
    return m;
}
void rb_undef(VALUE klass, ID mid);
static ID const_id_check(VALUE mod, VALUE name) {
    ID id = rb_to_id(name);
    if (!rb_is_const_id(id)) rb_name_error(id, "wrong constant name %s", RSTRING_PTR(rb_id2str(id)));
    (void)mod;
    return id;
}
static VALUE mod_const_get(int argc, const VALUE *argv, VALUE mod) {
    rb13_check_arity(argc, 1, 2);
    int inherit = argc < 2 || RTEST(argv[1]);
    if (STRING_P(argv[0]) && memchr(RSTRING_PTR(argv[0]), ':', (size_t)RSTRING_LEN(argv[0]))) {
        const char *p = RSTRING_PTR(argv[0]), *e = p + RSTRING_LEN(argv[0]);
        VALUE cur = mod;
        if (e - p >= 2 && p[0] == ':' && p[1] == ':') { cur = rb_cObject; p += 2; }
        while (p < e) {
            const char *q = p;
            while (q < e && *q != ':') q++;
            ID id = rb_intern2(p, q - p);
            if (!rb_is_const_id(id)) rb_name_error(id, "wrong constant name %s", rb_id2name(id));
            if (SPECIAL_CONST_P(cur) || (BUILTIN_TYPE(cur) != T_CLASS && BUILTIN_TYPE(cur) != T_MODULE))
                rb_raise(rb_eTypeError, "%s does not refer to class/module", RSTRING_PTR(rb_inspect(cur)));
            cur = inherit ? rb_const_get(cur, id) : rb_const_get_at(cur, id);
            p = q;
            if (p + 1 < e && p[0] == ':' && p[1] == ':') p += 2;
            else if (p < e) rb_name_error(id, "wrong constant name %s", RSTRING_PTR(argv[0]));
        }
        return cur;
    }
    ID id = const_id_check(mod, argv[0]);
    return inherit ? rb_const_get(mod, id) : rb_const_get_at(mod, id);
}
static VALUE mod_const_set(VALUE mod, VALUE name, VALUE v) { rb_const_set(mod, const_id_check(mod, name), v); return v; }
static VALUE mod_const_defined(int argc, const VALUE *argv, VALUE mod) {
    rb13_check_arity(argc, 1, 2);
    ID id = const_id_check(mod, argv[0]);
    return RB_BOOL(argc < 2 || RTEST(argv[1]) ? rb_const_defined(mod, id) : rb_const_defined_at(mod, id));
}
VALUE rb_mod_constants(int argc, const VALUE *argv, VALUE mod);
VALUE rb_mod_remove_const(VALUE mod, VALUE name);
VALUE rb_mod_const_missing(VALUE mod, VALUE name);
VALUE rb_mod_class_variables(int argc, const VALUE *argv, VALUE mod);
VALUE rb_mod_remove_cvar(VALUE mod, VALUE name);
static ID cvar_id(VALUE n) {
    ID id = rb_to_id(n);
    if (!rb_is_class_id(id)) rb_name_error(id, "`%s' is not allowed as a class variable name", rb_id2name(id));
    return id;
}
static VALUE mod_cvar_get(VALUE m, VALUE n) { return rb_cvar_get(m, cvar_id(n)); }
static VALUE mod_cvar_set(VALUE m, VALUE n, VALUE v) { rb_cvar_set(m, cvar_id(n), v); return v; }
static VALUE mod_cvar_defined(VALUE m, VALUE n) { return rb_cvar_defined(m, cvar_id(n)); }
static VALUE mod_private_constant(int argc, const VALUE *argv, VALUE m) {
    for (int i = 0; i < argc; i++) rb13_private_constant(m, rb_to_id(argv[i]));
    return Qnil;
}
static VALUE mod_public_constant(int argc, const VALUE *argv, VALUE m) {
    rclass_ext *x = RCLASS_EXT(m);
    for (int i = 0; i < argc; i++) {
        st_data_t k = (st_data_t)rb_to_id(argv[i]);
        if (x->const_priv && x->const_priv != (st_table *)1) st_delete(x->const_priv, &k, NULL);
    }
    return Qnil;
}
static VALUE mod_freeze(VALUE m) { rb_class_name(m); return rb_obj_freeze(m); }
static VALUE mod_initialize(VALUE m) {
    if (rb_block_given_p()) {
        extern VALUE rb_mod_module_exec(int, const VALUE *, VALUE);
        rb_mod_module_exec(1, &m, m);
    }
    return Qnil;
}
static VALUE class_initialize(int argc, const VALUE *argv, VALUE klass) {
    rb13_check_arity(argc, 0, 1);
    if (RCLASS_SUPER_RAW(klass) != 0 || klass == rb_cBasicObject) rb_raise(rb_eTypeError, "already initialized class");
    VALUE super = argc ? argv[0] : rb_cObject;
    rb_check_inheritable(super);
    RCLASS(klass)->super = super;
    RCLASS_EXT(klass)->allocator = RCLASS_EXT(super)->allocator;
    rb_singleton_class(klass);
    RCLASS(RBASIC(klass)->klass)->super = rb_singleton_class(super);
    rb_class_inherited(super, klass);
    mod_initialize(klass);
    return klass;
}
void rb_check_inheritable(VALUE super);
VALUE rb_class_inherited(VALUE super, VALUE klass);
static VALUE class_alloc_m(VALUE klass) {
    VALUE k = rb13_class_boot(0, T_CLASS);
    RBASIC(k)->klass = klass;
    return k;
}
static VALUE module_alloc_m(VALUE klass) {
    VALUE m = rb_module_new();
    RBASIC(m)->klass = klass;
    return m;
}
static VALUE class_superclass_m(VALUE k) { return rb_class_superclass(k); }
static VALUE class_instance_methods(int argc, const VALUE *argv, VALUE m) { return rb_class_instance_methods(argc, argv, m); }
static VALUE class_subclasses_hidden(VALUE k) {
    rclass_ext *x = RCLASS_EXT(k);
    return x->subclasses ? rb_ary_dup(x->subclasses) : rb_ary_new();
}

/* ------------------------------------------------------------------ nil / true / false */
static VALUE nil_to_s(VALUE o) { (void)o; static VALUE s; if (!s) { s = rb_str_freeze(RB13_STR("")); rb_gc_register_mark_object(s); } return s; }
static VALUE nil_to_a(VALUE o) { (void)o; return rb_ary_new(); }
static VALUE nil_to_h(VALUE o) { (void)o; return rb_hash_new(); }
static VALUE nil_to_i(VALUE o) { (void)o; return INT2FIX(0); }
static VALUE nil_to_f(VALUE o) { (void)o; return DBL2NUM(0.0); }
static VALUE nil_inspect(VALUE o) { (void)o; return RB13_STR("nil"); }
static VALUE nil_p_true(VALUE o) { (void)o; return Qtrue; }
static VALUE nil_and(VALUE a, VALUE b) { (void)a; (void)b; return Qfalse; }
static VALUE nil_or(VALUE a, VALUE b) { (void)a; return RB_BOOL(RTEST(b)); }
static VALUE true_to_s(VALUE o) { (void)o; return RB13_STR("true"); }
static VALUE false_to_s(VALUE o) { (void)o; return RB13_STR("false"); }
static VALUE true_and(VALUE a, VALUE b) { (void)a; return RB_BOOL(RTEST(b)); }
static VALUE true_or(VALUE a, VALUE b) { (void)a; (void)b; return Qtrue; }
static VALUE true_xor(VALUE a, VALUE b) { (void)a; return RB_BOOL(!RTEST(b)); }
static VALUE basic_obj_init(int argc, const VALUE *argv, VALUE self) { return obj_dummy_init(argc, argv, self); }
static VALUE basic_obj_id(VALUE o) { return rb_obj_id(o); }
static VALUE basic_equal(VALUE a, VALUE b) { return RB_BOOL(a == b); }
static VALUE basic_method_missing(int argc, const VALUE *argv, VALUE o) {
    if (argc < 1 || !SYMBOL_P(argv[0])) rb_raise(rb_eArgError, "no method name given");
    rb13_frame_t *f = rb13_th->cfp ? rb13_th->cfp->prev : NULL;
    int vcall = f && (f->flags & 128);
    return rb13_nomethod_error(o, rb_sym2id(argv[0]), argc - 1, argv + 1, vcall ? 3 : 0);
}
static VALUE basic_singleton_method_added(VALUE o, VALUE n) { (void)o; (void)n; return Qnil; }

/* ------------------------------------------------------------------ exceções */
static VALUE exc_initialize(int argc, const VALUE *argv, VALUE exc) {
    rb13_check_arity(argc, 0, 1);
    rb_ivar_set(exc, rb13_id_mesg, argc ? argv[0] : Qnil);
    return exc;
}
static VALUE exc_exception(int argc, const VALUE *argv, VALUE self) {
    if (argc == 0) return self;
    if (argc == 1 && self == argv[0]) return self;
    VALUE e = rb_obj_clone(self);
    exc_initialize(argc, argv, e);
    return e;
}
static VALUE exc_s_exception(int argc, const VALUE *argv, VALUE klass) { return class_new_instance_m(argc, argv, klass); }
static VALUE exc_to_s(VALUE exc) {
    VALUE m = rb_attr_get(exc, rb13_id_mesg);
    if (NIL_P(m)) return rb_class_name(rb_obj_class(exc));
    return rb_String(m);
}
static VALUE exc_message(VALUE exc) { return rb_funcall(exc, rb13_id_to_s, 0); }
static VALUE exc_inspect(VALUE exc) {
    VALUE kn = rb_class_name(rb_obj_class(exc));
    VALUE s = rb_funcall(exc, rb13_id_to_s, 0);
    if (!STRING_P(s) || RSTRING_LEN(s) == 0) return kn;
    VALUE r = rb_str_new_cstr("#<");
    rb_str_append(r, kn);
    rb_str_cat(r, ": ", 2);
    rb_str_append(r, s);
    rb_str_cat(r, ">", 1);
    return r;
}
static VALUE exc_backtrace(VALUE exc) {
    VALUE bt = rb_attr_get(exc, rb13_id_bt);
    return bt;
}
static VALUE exc_set_backtrace(VALUE exc, VALUE bt) {
    if (NIL_P(bt)) return rb_ivar_set(exc, rb13_id_bt, Qnil);
    if (STRING_P(bt)) bt = rb_ary_new_from_values(1, &bt);
    else if (!ARRAY_P(bt)) rb_raise(rb_eTypeError, "backtrace must be Array of String");
    for (long i = 0; i < RARRAY_LEN(bt); i++)
        if (!STRING_P(RARRAY_AREF(bt, i))) rb_raise(rb_eTypeError, "backtrace must be Array of String");
    return rb_ivar_set(exc, rb13_id_bt, bt);
}
static VALUE exc_cause(VALUE exc) { return rb_attr_get(exc, rb13_id_cause); }
static VALUE exc_equal(VALUE a, VALUE b) {
    if (a == b) return Qtrue;
    if (rb_obj_class(a) != rb_obj_class(b)) return Qfalse;
    return RB_BOOL(rb13_obj_equal(rb_funcall(a, rb13_id_message, 0), rb_funcall(b, rb13_id_message, 0)) &&
                   rb13_obj_equal(rb_funcall(a, rb13_id_backtrace, 0), rb_funcall(b, rb13_id_backtrace, 0)));
}
VALUE rb13_exc_full_message(VALUE exc) {
    VALUE bt = rb_funcall(exc, rb13_id_backtrace, 0);
    VALUE msg = rb_funcall(exc, rb13_id_message, 0);
    if (!STRING_P(msg)) msg = rb_obj_as_string(msg);
    VALUE kn = rb_class_name(rb_obj_class(exc));
    VALUE s = rb_str_new(0, 0);
    if (ARRAY_P(bt) && RARRAY_LEN(bt) > 0) {
        rb_str_append(s, RARRAY_AREF(bt, 0));
        rb_str_cat(s, ": ", 2);
    } else {
        rb_str_cat_cstr(s, rb13_cur_file());
        rb_str_cat(s, ": ", 2);
    }
    if (RSTRING_LEN(msg) == 0) rb_str_append(s, kn);
    else {
        const char *p = RSTRING_PTR(msg), *nl = memchr(p, '\n', (size_t)RSTRING_LEN(msg));
        long first = nl ? nl - p : RSTRING_LEN(msg);
        rb_str_cat(s, p, first);
        rb_str_cat(s, " (", 2);
        rb_str_append(s, kn);
        rb_str_cat(s, ")", 1);
        if (nl) rb_str_cat(s, nl, RSTRING_LEN(msg) - first);
    }
    rb_str_cat(s, "\n", 1);
    if (ARRAY_P(bt))
        for (long i = 1; i < RARRAY_LEN(bt); i++) {
            rb_str_cat(s, "\tfrom ", 6);
            rb_str_append(s, RARRAY_AREF(bt, i));
            rb_str_cat(s, "\n", 1);
        }
    VALUE cause = rb_attr_get(exc, rb13_id_cause);
    if (!NIL_P(cause) && cause != exc && RTEST(rb_obj_is_kind_of(cause, rb_eException))) {
        VALUE c = rb13_exc_full_message(cause);
        rb_str_append(s, c);
    }
    return s;
}
static VALUE exc_full_message(int argc, const VALUE *argv, VALUE exc) { (void)argc; (void)argv; return rb13_exc_full_message(exc); }
static VALUE exc_backtrace_locations(VALUE exc) { (void)exc; return Qnil; }
/* SystemExit */
static VALUE exit_initialize(int argc, const VALUE *argv, VALUE exc) {
    VALUE st = INT2FIX(0);
    if (argc > 0) {
        if (argv[0] == Qtrue) { st = INT2FIX(0); argc--; argv++; }
        else if (argv[0] == Qfalse) { st = INT2FIX(1); argc--; argv++; }
        else if (FIXNUM_P(argv[0])) { st = argv[0]; argc--; argv++; }
    }
    VALUE m = argc > 0 ? argv[0] : RB13_STR("exit");
    exc_initialize(1, &m, exc);
    rb_ivar_set(exc, rb13_id_status, st);
    return exc;
}
static VALUE exit_status(VALUE exc) { return rb_attr_get(exc, rb13_id_status); }
static VALUE exit_success_p(VALUE exc) {
    VALUE s = rb_attr_get(exc, rb13_id_status);
    return RB_BOOL(NIL_P(s) || s == INT2FIX(0));
}
/* NameError / NoMethodError */
static VALUE name_err_initialize(int argc, const VALUE *argv, VALUE exc) {
    VALUE name = Qnil, recv = Qundef;
    if (argc > 0) {
        VALUE h = rb_check_hash_type(argv[argc - 1]);
        if (!NIL_P(h) && argc > 1) {
            recv = rb_hash_lookup2(h, rb_id2sym(rb13_id_receiver), Qundef);
            argc--;
        }
    }
    if (argc > 1) name = argv[1];
    exc_initialize(argc > 0 ? 1 : 0, argv, exc);
    rb_ivar_set(exc, rb13_id_name, name);
    if (recv != Qundef) rb_ivar_set(exc, rb13_id_receiver, recv);
    return exc;
}
static VALUE name_err_name(VALUE exc) { return rb_attr_get(exc, rb13_id_name); }
static VALUE name_err_receiver(VALUE exc) {
    VALUE r = rb13_ivar_lookup(exc, rb13_id_receiver, Qundef);
    if (r == Qundef) rb_raise(rb_eArgError, "no receiver is available");
    return r;
}
static VALUE name_err_local_variables(VALUE exc) { (void)exc; return rb_ary_new(); }
static VALUE nometh_err_initialize(int argc, const VALUE *argv, VALUE exc) {
    VALUE args = Qnil;
    int n = argc;
    if (n > 0 && HASH_P(argv[n - 1]) && n > 2) n--;
    if (n > 2) args = argv[2];
    name_err_initialize(argc > 2 ? 2 : argc, argv, exc);
    rb_ivar_set(exc, rb13_id_args, NIL_P(args) ? rb_ary_new() : args);
    return exc;
}
static VALUE nometh_err_args(VALUE exc) { return rb_attr_get(exc, rb13_id_args); }
static VALUE nometh_err_private_call(VALUE exc) { (void)exc; return Qfalse; }
/* KeyError / StopIteration / FrozenError */
static VALUE key_err_initialize(int argc, const VALUE *argv, VALUE exc) {
    VALUE recv = Qundef, key = Qundef;
    if (argc > 0) {
        VALUE h = rb_check_hash_type(argv[argc - 1]);
        if (!NIL_P(h)) {
            recv = rb_hash_lookup2(h, rb_id2sym(rb13_id_receiver), Qundef);
            key = rb_hash_lookup2(h, rb_id2sym(rb13_id_key), Qundef);
            if (recv != Qundef || key != Qundef) argc--;
        }
    }
    exc_initialize(argc, argv, exc);
    if (recv != Qundef) rb_ivar_set(exc, rb13_id_receiver, recv);
    if (key != Qundef) rb_ivar_set(exc, rb13_id_key, key);
    return exc;
}
static VALUE key_err_key(VALUE exc) {
    VALUE k = rb13_ivar_lookup(exc, rb13_id_key, Qundef);
    if (k == Qundef) rb_raise(rb_eArgError, "no key is available");
    return k;
}
static VALUE stopiter_result(VALUE exc) { return rb_attr_get(exc, rb13_id_result); }
static VALUE frozen_err_initialize(int argc, const VALUE *argv, VALUE exc) {
    VALUE recv = Qundef;
    if (argc > 1) {
        VALUE h = rb_check_hash_type(argv[argc - 1]);
        if (!NIL_P(h)) { recv = rb_hash_lookup2(h, rb_id2sym(rb13_id_receiver), Qundef); argc--; }
    }
    exc_initialize(argc, argv, exc);
    if (recv != Qundef) rb_ivar_set(exc, rb13_id_receiver, recv);
    return exc;
}
/* SystemCallError e Errno */
static st_table *errno_classes;
static VALUE syserr_class_of(int e) {
    st_data_t v;
    if (errno_classes && st_lookup(errno_classes, (st_data_t)e, &v)) return (VALUE)v;
    return rb_eSystemCallError;
}
static VALUE syserr_initialize(int argc, const VALUE *argv, VALUE exc) {
    VALUE klass = rb_obj_class(exc);
    VALUE mesg = Qnil, err = Qnil, func = Qnil;
    if (klass == rb_eSystemCallError) {
        rb13_check_arity(argc, 1, 3);
        mesg = argv[0];
        if (argc > 1) err = argv[1];
        if (argc > 2) func = argv[2];
        if (argc == 1 && FIXNUM_P(mesg)) { err = mesg; mesg = Qnil; }
        if (!NIL_P(err)) {
            VALUE k = syserr_class_of(NUM2INT(err));
            if (k != rb_eSystemCallError) RBASIC(exc)->klass = k;
        }
    } else {
        rb13_check_arity(argc, 0, 2);
        if (argc > 0) mesg = argv[0];
        if (argc > 1) func = argv[1];
        err = rb_const_get(klass, rb_intern("Errno"));
    }
    const char *es = NIL_P(err) ? "unknown error" : strerror(NUM2INT(err));
    VALUE s;
    if (NIL_P(mesg)) s = rb_str_new_cstr(es);
    else {
        VALUE m = rb_String(mesg);
        if (!NIL_P(func)) s = rb_sprintf("%s @ %s - %s", es, RSTRING_PTR(rb_String(func)), RSTRING_PTR(m));
        else s = rb_sprintf("%s - %s", es, RSTRING_PTR(m));
    }
    exc_initialize(1, &s, exc);
    rb_ivar_set(exc, rb13_id_errno, err);
    return exc;
}
static VALUE syserr_errno(VALUE exc) { return rb_attr_get(exc, rb13_id_errno); }
static VALUE syserr_eqq(VALUE klass, VALUE exc) {
    if (!RTEST(rb_obj_is_kind_of(exc, rb_eSystemCallError))) {
        if (!rb_respond_to(exc, rb13_id_errno)) return Qfalse;
    } else if (klass == rb_eSystemCallError) return Qtrue;
    VALUE n = rb_funcall(exc, rb13_id_errno, 0);
    VALUE m = rb_const_get(klass, rb_intern("Errno"));
    return RB_BOOL(rb13_obj_equal(n, m));
}
VALUE rb_syserr_new(int e, const char *msg) {
    VALUE m = msg ? rb_str_new_cstr(msg) : Qnil;
    VALUE a[2] = {m, INT2FIX(e)};
    return rb_class_new_instance(2, a, rb_eSystemCallError);
}
VALUE rb_syserr_new_str(int e, VALUE msg) {
    VALUE a[2] = {msg, INT2FIX(e)};
    return rb_class_new_instance(2, a, rb_eSystemCallError);
}
void rb_syserr_fail(int e, const char *msg) { rb_exc_raise(rb_syserr_new(e, msg)); }
void rb_syserr_fail_str(int e, VALUE msg) { rb_exc_raise(rb_syserr_new_str(e, msg)); }
void rb_sys_fail(const char *msg) {
    int e = rb13_errno;
    if (e == 0) rb_bug("rb_sys_fail(%s) - errno == 0", msg ? msg : "");
    rb_syserr_fail(e, msg);
}
void rb_sys_fail_str(VALUE msg) {
    int e = rb13_errno;
    if (e == 0) rb_bug("rb_sys_fail_str - errno == 0");
    rb_syserr_fail_str(e, msg);
}
static void mod_fail(VALUE mod, int e, VALUE msg) {
    VALUE exc = rb_syserr_new_str(e, msg);
    rb_extend_object(exc, mod);
    rb_exc_raise(exc);
}
void rb_mod_sys_fail(VALUE mod, const char *msg) { mod_fail(mod, rb13_errno, msg ? rb_str_new_cstr(msg) : Qnil); }
void rb_mod_sys_fail_str(VALUE mod, VALUE msg) { mod_fail(mod, rb13_errno, msg); }
void rb_mod_syserr_fail(VALUE mod, int e, const char *msg) { mod_fail(mod, e, msg ? rb_str_new_cstr(msg) : Qnil); }
void rb_mod_syserr_fail_str(VALUE mod, int e, VALUE msg) { mod_fail(mod, e, msg); }
void rb_loaderror(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    VALUE m = rb_vsprintf(fmt, ap);
    va_end(ap);
    VALUE e = rb_exc_new_str(rb_eLoadError, m);
    rb_ivar_set(e, rb13_id_path, Qnil);
    rb_exc_raise(e);
}
void rb_loaderror_with_path(VALUE path, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    VALUE m = rb_vsprintf(fmt, ap);
    va_end(ap);
    VALUE e = rb_exc_new_str(rb_eLoadError, m);
    rb_ivar_set(e, rb13_id_path, path);
    rb_exc_raise(e);
}
static VALUE load_err_path(VALUE e) { return rb_attr_get(e, rb13_id_path); }
static VALUE uncaught_tag(VALUE e) { return rb_attr_get(e, rb_intern("tag")); }
static VALUE uncaught_value(VALUE e) { return rb_attr_get(e, rb_intern("value")); }
static VALUE uncaught_init(int argc, const VALUE *argv, VALUE e) {
    rb13_check_arity(argc, 1, 3);
    exc_initialize(argc > 2 ? 1 : 0, argc > 2 ? argv + 2 : argv, e);
    rb_ivar_set(e, rb_intern("tag"), argv[0]);
    rb_ivar_set(e, rb_intern("value"), argc > 1 ? argv[1] : Qnil);
    return e;
}
static VALUE uncaught_to_s(VALUE e) {
    VALUE m = rb_attr_get(e, rb13_id_mesg);
    if (!NIL_P(m)) return m;
    return rb_sprintf("uncaught throw %s", RSTRING_PTR(rb_inspect(rb_attr_get(e, rb_intern("tag")))));
}
static VALUE localjump_reason(VALUE e) { VALUE r = rb_attr_get(e, rb_intern("@reason")); return NIL_P(r) ? rb_id2sym(rb_intern("noreason")) : r; }
static VALUE localjump_exit_value(VALUE e) { return rb_attr_get(e, rb_intern("@exit_value")); }

static const struct { const char *name; int no; } errnos[] = {
    {"EPERM", 1}, {"ENOENT", 2}, {"ESRCH", 3}, {"EINTR", 4}, {"EIO", 5}, {"ENXIO", 6}, {"E2BIG", 7}, {"ENOEXEC", 8},
    {"EBADF", 9}, {"ECHILD", 10}, {"EDEADLK", 11}, {"ENOMEM", 12}, {"EACCES", 13}, {"EFAULT", 14}, {"ENOTBLK", 15},
    {"EBUSY", 16}, {"EEXIST", 17}, {"EXDEV", 18}, {"ENODEV", 19}, {"ENOTDIR", 20}, {"EISDIR", 21}, {"EINVAL", 22},
    {"ENFILE", 23}, {"EMFILE", 24}, {"ENOTTY", 25}, {"ETXTBSY", 26}, {"EFBIG", 27}, {"ENOSPC", 28}, {"ESPIPE", 29},
    {"EROFS", 30}, {"EMLINK", 31}, {"EPIPE", 32}, {"EDOM", 33}, {"ERANGE", 34}, {"EAGAIN", 35}, {"EINPROGRESS", 36},
    {"EALREADY", 37}, {"ENOTSOCK", 38}, {"EDESTADDRREQ", 39}, {"EMSGSIZE", 40}, {"EPROTOTYPE", 41}, {"ENOPROTOOPT", 42},
    {"EPROTONOSUPPORT", 43}, {"ESOCKTNOSUPPORT", 44}, {"ENOTSUP", 45}, {"EPFNOSUPPORT", 46}, {"EAFNOSUPPORT", 47},
    {"EADDRINUSE", 48}, {"EADDRNOTAVAIL", 49}, {"ENETDOWN", 50}, {"ENETUNREACH", 51}, {"ENETRESET", 52},
    {"ECONNABORTED", 53}, {"ECONNRESET", 54}, {"ENOBUFS", 55}, {"EISCONN", 56}, {"ENOTCONN", 57}, {"ESHUTDOWN", 58},
    {"ETOOMANYREFS", 59}, {"ETIMEDOUT", 60}, {"ECONNREFUSED", 61}, {"ELOOP", 62}, {"ENAMETOOLONG", 63}, {"EHOSTDOWN", 64},
    {"EHOSTUNREACH", 65}, {"ENOTEMPTY", 66}, {"EPROCLIM", 67}, {"EUSERS", 68}, {"EDQUOT", 69}, {"ESTALE", 70},
    {"EREMOTE", 71}, {"ENOLCK", 77}, {"ENOSYS", 78}, {"EOVERFLOW", 84}, {"ECANCELED", 89}, {"EIDRM", 90}, {"ENOMSG", 91},
    {"EILSEQ", 92}, {"EBADMSG", 94}, {"EMULTIHOP", 95}, {"ENODATA", 96}, {"ENOLINK", 97}, {"ENOSR", 98}, {"ENOSTR", 99},
    {"EPROTO", 100}, {"ETIME", 101}, {"EOPNOTSUPP", 102}, {"ENOTRECOVERABLE", 104}, {"EOWNERDEAD", 105}, {0, 0}};
static void init_errno(void) {
    rb_mErrno = rb_define_module("Errno");
    errno_classes = st_init_numtable();
    VALUE noerr = rb_define_class_under(rb_mErrno, "NOERROR", rb_eSystemCallError);
    rb_define_const(noerr, "Errno", INT2FIX(0));
    for (int i = 0; errnos[i].name; i++) {
        st_data_t v;
        if (st_lookup(errno_classes, (st_data_t)errnos[i].no, &v)) {
            rb_define_const(rb_mErrno, errnos[i].name, (VALUE)v);
            continue;
        }
        VALUE k = rb_define_class_under(rb_mErrno, errnos[i].name, rb_eSystemCallError);
        rb_define_const(k, "Errno", INT2FIX(errnos[i].no));
        st_insert(errno_classes, (st_data_t)errnos[i].no, (st_data_t)k);
    }
}

/* ------------------------------------------------------------------ caminho para classe */
VALUE rb_path_to_class(VALUE path) {
    VALUE s = rb_String(path);
    const char *p = RSTRING_PTR(s), *e = p + RSTRING_LEN(s);
    if (p == e || *p == '#') rb_raise(rb_eArgError, "can't retrieve anonymous class %s", RSTRING_PTR(s));
    VALUE c = rb_cObject;
    while (p < e) {
        const char *q = p;
        while (q < e && *q != ':') q++;
        ID id = rb_intern2(p, q - p);
        int found;
        VALUE v = rb13_const_lookup(c, id, 1, c != rb_cObject, &found);
        if (!found || !rb_is_const_id(id)) rb_raise(rb_eArgError, "undefined class/module %.*s", (int)(q - RSTRING_PTR(s)), RSTRING_PTR(s));
        if (SPECIAL_CONST_P(v) || (BUILTIN_TYPE(v) != T_CLASS && BUILTIN_TYPE(v) != T_MODULE))
            rb_raise(rb_eTypeError, "%s does not refer to class/module", RSTRING_PTR(s));
        c = v;
        p = q;
        if (p < e) {
            if (e - p < 2 || p[1] != ':') rb_raise(rb_eArgError, "undefined class/module %s", RSTRING_PTR(s));
            p += 2;
        }
    }
    return c;
}
VALUE rb_path2class(const char *path) { return rb_path_to_class(rb_str_new_cstr(path)); }

/* ------------------------------------------------------------------ inicialização */
static VALUE obj_init_copy_m(VALUE a, VALUE b) { return init_copy_m(a, b); }
static VALUE obj_init_dup(VALUE a, VALUE b) { rb_funcall(a, rb13_id_initialize_copy, 1, b); return a; }
static VALUE obj_to_s_m(VALUE o) { return rb_any_to_s(o); }
static VALUE obj_instance_variable_names_unused(VALUE o) { return rb_obj_instance_variables(o); }
static VALUE obj_tainted_m(VALUE o) { return rb_obj_tainted(o); }
static VALUE obj_taint_m(VALUE o) { return rb_obj_taint(o); }
static VALUE obj_untaint_m(VALUE o) { return rb_obj_untaint(o); }
static VALUE obj_eql_m(VALUE a, VALUE b) { return RB_BOOL(a == b); }
static VALUE obj_cmp(VALUE a, VALUE b) { return rb13_obj_equal(a, b) ? INT2FIX(0) : Qnil; }
static VALUE obj_method_m(VALUE o, VALUE n) { return rb_obj_method(o, n); }
static VALUE obj_hash_m(VALUE o) { return obj_hash(o); }

void rb13_init_core(void) {
    VALUE O = rb_cObject, B = rb_cBasicObject, M = rb_cModule, C = rb_cClass, K = rb_mKernel;
    rb_define_alloc_func(B, obj_alloc_default);
    rb_define_private_method(B, "initialize", (VALUE(*)())basic_obj_init, -1);
    rb_define_method(B, "==", (VALUE(*)())basic_equal, 1);
    rb_define_method(B, "equal?", (VALUE(*)())basic_equal, 1);
    rb_define_method(B, "!", (VALUE(*)())obj_not, 0);
    rb_define_method(B, "!=", (VALUE(*)())obj_neq, 1);
    rb_define_method(B, "__id__", (VALUE(*)())basic_obj_id, 0);
    rb_define_method(B, "__send__", (VALUE(*)())obj_send, -1);
    rb_define_private_method(B, "method_missing", (VALUE(*)())basic_method_missing, -1);
    rb_define_private_method(B, "singleton_method_added", (VALUE(*)())basic_singleton_method_added, 1);
    rb_define_private_method(B, "singleton_method_removed", (VALUE(*)())basic_singleton_method_added, 1);
    rb_define_private_method(B, "singleton_method_undefined", (VALUE(*)())basic_singleton_method_added, 1);

    rb_define_method(K, "nil?", (VALUE(*)())obj_nil_p, 0);
    rb_define_method(K, "===", (VALUE(*)())obj_eqq, 1);
    rb_define_method(K, "=~", (VALUE(*)())obj_match, 1);
    rb_define_method(K, "!~", (VALUE(*)())obj_nmatch, 1);
    rb_define_method(K, "eql?", (VALUE(*)())obj_eql_m, 1);
    rb_define_method(K, "hash", (VALUE(*)())obj_hash_m, 0);
    rb_define_method(K, "<=>", (VALUE(*)())obj_cmp, 1);
    rb_define_method(K, "class", (VALUE(*)())obj_class_m, 0);
    rb_define_method(K, "singleton_class", (VALUE(*)())obj_singleton_class_m, 0);
    rb_define_method(K, "clone", (VALUE(*)())obj_clone_m, -1);
    rb_define_method(K, "dup", (VALUE(*)())rb_obj_dup, 0);
    rb_define_method(K, "itself", (VALUE(*)())obj_itself, 0);
    rb_define_method(K, "yield_self", (VALUE(*)())obj_then, 0);
    rb_define_method(K, "then", (VALUE(*)())obj_then, 0);
    rb_define_method(K, "tap", (VALUE(*)())obj_tap, 0);
    rb_define_method(K, "taint", (VALUE(*)())obj_taint_m, 0);
    rb_define_method(K, "tainted?", (VALUE(*)())obj_tainted_m, 0);
    rb_define_method(K, "untaint", (VALUE(*)())obj_untaint_m, 0);
    rb_define_method(K, "untrust", (VALUE(*)())obj_taint_m, 0);
    rb_define_method(K, "untrusted?", (VALUE(*)())obj_tainted_m, 0);
    rb_define_method(K, "trust", (VALUE(*)())obj_untaint_m, 0);
    rb_define_method(K, "freeze", (VALUE(*)())obj_freeze_m, 0);
    rb_define_method(K, "frozen?", (VALUE(*)())f_frozen_p, 0);
    rb_define_method(K, "to_s", (VALUE(*)())obj_to_s_m, 0);
    rb_define_method(K, "inspect", (VALUE(*)())obj_inspect, 0);
    rb_define_method(K, "methods", (VALUE(*)())obj_methods, -1);
    rb_define_method(K, "singleton_methods", (VALUE(*)())rb_obj_singleton_methods, -1);
    rb_define_method(K, "protected_methods", (VALUE(*)())obj_protected_methods, -1);
    rb_define_method(K, "private_methods", (VALUE(*)())obj_private_methods, -1);
    rb_define_method(K, "public_methods", (VALUE(*)())obj_public_methods, -1);
    rb_define_method(K, "instance_variables", (VALUE(*)())obj_instance_variables_m, 0);
    rb_define_method(K, "instance_variable_get", (VALUE(*)())obj_ivar_get, 1);
    rb_define_method(K, "instance_variable_set", (VALUE(*)())obj_ivar_set, 2);
    rb_define_method(K, "instance_variable_defined?", (VALUE(*)())obj_ivar_defined, 1);
    rb_define_method(K, "remove_instance_variable", (VALUE(*)())obj_remove_iv, 1);
    rb_define_method(K, "instance_of?", (VALUE(*)())obj_instance_of, 1);
    rb_define_method(K, "kind_of?", (VALUE(*)())obj_is_a, 1);
    rb_define_method(K, "is_a?", (VALUE(*)())obj_is_a, 1);
    rb_define_method(K, "respond_to?", (VALUE(*)())obj_respond_to_m, -1);
    rb_define_private_method(K, "respond_to_missing?", (VALUE(*)())obj_rtm, 2);
    rb_define_method(K, "send", (VALUE(*)())obj_send, -1);
    rb_define_method(K, "public_send", (VALUE(*)())obj_public_send, -1);
    rb_define_method(K, "object_id", (VALUE(*)())basic_obj_id, 0);
    rb_define_method(K, "method", (VALUE(*)())obj_method_m, 1);
    rb_define_method(K, "public_method", (VALUE(*)())obj_public_method, 1);
    rb_define_method(K, "singleton_method", (VALUE(*)())obj_singleton_method, 1);
    rb_define_method(K, "define_singleton_method", (VALUE(*)())obj_define_singleton_method, -1);
    rb_define_method(K, "extend", (VALUE(*)())obj_extend, -1);
    rb_define_method(K, "display", (VALUE(*)())obj_display, -1);
    rb_define_method(K, "to_enum", (VALUE(*)())obj_enum_for, -1);
    rb_define_method(K, "enum_for", (VALUE(*)())obj_enum_for, -1);
    rb_define_private_method(K, "initialize_copy", (VALUE(*)())obj_init_copy_m, 1);
    rb_define_private_method(K, "initialize_dup", (VALUE(*)())obj_init_dup, 1);
    rb_define_private_method(K, "initialize_clone", (VALUE(*)())obj_init_dup, -1);
    rb_define_global_function("Integer", (VALUE(*)())f_integer, -1);
    rb_define_global_function("Float", (VALUE(*)())f_float, -1);
    rb_define_global_function("String", (VALUE(*)())f_string, 1);
    rb_define_global_function("Array", (VALUE(*)())f_array, 1);
    rb_define_global_function("Hash", (VALUE(*)())f_hash, 1);
    rb_define_global_function("raise", (VALUE(*)())f_raise, -1);
    rb_define_global_function("fail", (VALUE(*)())f_raise, -1);
    rb_define_global_function("loop", (VALUE(*)())f_loop, 0);
    rb_define_global_function("catch", (VALUE(*)())f_catch, -1);
    rb_define_global_function("throw", (VALUE(*)())f_throw, -1);
    rb_define_global_function("block_given?", (VALUE(*)())f_block_given, 0);
    rb_define_global_function("iterator?", (VALUE(*)())f_block_given, 0);
    rb_define_global_function("proc", (VALUE(*)())f_proc, 0);
    rb_define_global_function("lambda", (VALUE(*)())f_lambda, 0);
    rb_define_global_function("caller", (VALUE(*)())f_caller, -1);
    (void)obj_instance_variable_names_unused;

    rb_define_alloc_func(M, module_alloc_m);
    rb_define_method(M, "freeze", (VALUE(*)())mod_freeze, 0);
    rb_define_method(M, "===", (VALUE(*)())mod_eqq, 1);
    rb_define_method(M, "==", (VALUE(*)())basic_equal, 1);
    rb_define_method(M, "<=>", (VALUE(*)())mod_cmp, 1);
    rb_define_method(M, "<", (VALUE(*)())mod_lt, 1);
    rb_define_method(M, "<=", (VALUE(*)())mod_le, 1);
    rb_define_method(M, ">", (VALUE(*)())mod_gt, 1);
    rb_define_method(M, ">=", (VALUE(*)())mod_ge, 1);
    rb_define_method(M, "to_s", (VALUE(*)())mod_to_s, 0);
    rb_define_alias(M, "inspect", "to_s");
    rb_define_method(M, "name", (VALUE(*)())mod_name_m, 0);
    rb_define_method(M, "ancestors", (VALUE(*)())mod_ancestors_m, 0);
    rb_define_method(M, "included_modules", (VALUE(*)())mod_included_modules_m, 0);
    rb_define_method(M, "include?", (VALUE(*)())mod_include_p_m, 1);
    rb_define_method(M, "include", (VALUE(*)())mod_include, -1);
    rb_define_method(M, "prepend", (VALUE(*)())mod_prepend, -1);
    rb_define_private_method(M, "append_features", (VALUE(*)())mod_append_features, 1);
    rb_define_private_method(M, "prepend_features", (VALUE(*)())mod_prepend_features, 1);
    rb_define_private_method(M, "extend_object", (VALUE(*)())mod_extend_object, 1);
    rb_define_private_method(M, "included", (VALUE(*)())mod_hook_noop, 1);
    rb_define_private_method(M, "extended", (VALUE(*)())mod_hook_noop, 1);
    rb_define_private_method(M, "prepended", (VALUE(*)())mod_hook_noop, 1);
    rb_define_private_method(M, "method_added", (VALUE(*)())mod_hook_noop, 1);
    rb_define_private_method(M, "method_removed", (VALUE(*)())mod_hook_noop, 1);
    rb_define_private_method(M, "method_undefined", (VALUE(*)())mod_hook_noop, 1);
    rb_define_method(M, "attr", (VALUE(*)())mod_attr, -1);
    rb_define_method(M, "attr_reader", (VALUE(*)())mod_attr_reader, -1);
    rb_define_method(M, "attr_writer", (VALUE(*)())mod_attr_writer, -1);
    rb_define_method(M, "attr_accessor", (VALUE(*)())mod_attr_accessor, -1);
    rb_define_method(M, "public", (VALUE(*)())mod_public, -1);
    rb_define_method(M, "private", (VALUE(*)())mod_private, -1);
    rb_define_method(M, "protected", (VALUE(*)())mod_protected, -1);
    rb_define_method(M, "module_function", (VALUE(*)())mod_module_function, -1);
    rb_define_method(M, "private_class_method", (VALUE(*)())mod_private_class_method, -1);
    rb_define_method(M, "public_class_method", (VALUE(*)())mod_public_class_method, -1);
    rb_define_method(M, "instance_methods", (VALUE(*)())class_instance_methods, -1);
    rb_define_method(M, "public_instance_methods", (VALUE(*)())rb_class_public_instance_methods, -1);
    rb_define_method(M, "private_instance_methods", (VALUE(*)())rb_class_private_instance_methods, -1);
    rb_define_method(M, "protected_instance_methods", (VALUE(*)())rb_class_protected_instance_methods, -1);
    rb_define_method(M, "method_defined?", (VALUE(*)())mod_method_defined, -1);
    rb_define_method(M, "public_method_defined?", (VALUE(*)())mod_public_method_defined, 1);
    rb_define_method(M, "private_method_defined?", (VALUE(*)())mod_private_method_defined, 1);
    rb_define_method(M, "protected_method_defined?", (VALUE(*)())mod_protected_method_defined, 1);
    rb_define_method(M, "instance_method", (VALUE(*)())mod_instance_method, 1);
    rb_define_method(M, "public_instance_method", (VALUE(*)())mod_public_instance_method, 1);
    rb_define_method(M, "define_method", (VALUE(*)())mod_define_method, -1);
    rb_define_method(M, "alias_method", (VALUE(*)())mod_alias_method, 2);
    rb_define_method(M, "remove_method", (VALUE(*)())mod_remove_method, -1);
    rb_define_method(M, "undef_method", (VALUE(*)())mod_undef_method, -1);
    rb_define_method(M, "const_get", (VALUE(*)())mod_const_get, -1);
    rb_define_method(M, "const_set", (VALUE(*)())mod_const_set, 2);
    rb_define_method(M, "const_defined?", (VALUE(*)())mod_const_defined, -1);
    rb_define_method(M, "constants", (VALUE(*)())rb_mod_constants, -1);
    rb_define_private_method(M, "remove_const", (VALUE(*)())rb_mod_remove_const, 1);
    rb_define_method(M, "const_missing", (VALUE(*)())rb_mod_const_missing, 1);
    rb_define_method(M, "class_variables", (VALUE(*)())rb_mod_class_variables, -1);
    rb_define_method(M, "class_variable_get", (VALUE(*)())mod_cvar_get, 1);
    rb_define_method(M, "class_variable_set", (VALUE(*)())mod_cvar_set, 2);
    rb_define_method(M, "class_variable_defined?", (VALUE(*)())mod_cvar_defined, 1);
    rb_define_method(M, "remove_class_variable", (VALUE(*)())rb_mod_remove_cvar, 1);
    rb_define_method(M, "private_constant", (VALUE(*)())mod_private_constant, -1);
    rb_define_method(M, "public_constant", (VALUE(*)())mod_public_constant, -1);
    rb_define_private_method(M, "initialize", (VALUE(*)())mod_initialize, 0);
    rb_define_private_method(M, "initialize_copy", (VALUE(*)())rb_mod_init_copy, 1);

    rb_undef_alloc_func(C);
    rb_define_alloc_func(C, class_alloc_m);
    rb_define_method(C, "allocate", (VALUE(*)())class_allocate_m, 0);
    rb_define_method(C, "new", (VALUE(*)())class_new_instance_m, -1);
    rb_define_method(C, "superclass", (VALUE(*)())class_superclass_m, 0);
    rb_define_private_method(C, "initialize", (VALUE(*)())class_initialize, -1);
    rb_define_private_method(C, "inherited", (VALUE(*)())mod_hook_noop, 1);
    rb_define_method(C, "__subclasses__", (VALUE(*)())class_subclasses_hidden, 0);
    rb_undef_method(C, "extend_object");
    rb_undef_method(C, "append_features");
    rb_undef_method(C, "prepend_features");
    rb_undef_method(C, "module_function");

    rb_cNilClass = rb_define_class("NilClass", O);
    rb_define_method(rb_cNilClass, "to_s", (VALUE(*)())nil_to_s, 0);
    rb_define_method(rb_cNilClass, "to_a", (VALUE(*)())nil_to_a, 0);
    rb_define_method(rb_cNilClass, "to_h", (VALUE(*)())nil_to_h, 0);
    rb_define_method(rb_cNilClass, "to_i", (VALUE(*)())nil_to_i, 0);
    rb_define_method(rb_cNilClass, "to_f", (VALUE(*)())nil_to_f, 0);
    rb_define_method(rb_cNilClass, "inspect", (VALUE(*)())nil_inspect, 0);
    rb_define_method(rb_cNilClass, "nil?", (VALUE(*)())nil_p_true, 0);
    rb_define_method(rb_cNilClass, "&", (VALUE(*)())nil_and, 1);
    rb_define_method(rb_cNilClass, "|", (VALUE(*)())nil_or, 1);
    rb_define_method(rb_cNilClass, "^", (VALUE(*)())nil_or, 1);
    rb_undef_alloc_func(rb_cNilClass);
    rb_undef_method(RBASIC(rb_cNilClass)->klass, "new");
    rb_cTrueClass = rb_define_class("TrueClass", O);
    rb_define_method(rb_cTrueClass, "to_s", (VALUE(*)())true_to_s, 0);
    rb_define_alias(rb_cTrueClass, "inspect", "to_s");
    rb_define_method(rb_cTrueClass, "&", (VALUE(*)())true_and, 1);
    rb_define_method(rb_cTrueClass, "|", (VALUE(*)())true_or, 1);
    rb_define_method(rb_cTrueClass, "^", (VALUE(*)())true_xor, 1);
    rb_undef_alloc_func(rb_cTrueClass);
    rb_undef_method(RBASIC(rb_cTrueClass)->klass, "new");
    rb_cFalseClass = rb_define_class("FalseClass", O);
    rb_define_method(rb_cFalseClass, "to_s", (VALUE(*)())false_to_s, 0);
    rb_define_alias(rb_cFalseClass, "inspect", "to_s");
    rb_define_method(rb_cFalseClass, "&", (VALUE(*)())nil_and, 1);
    rb_define_method(rb_cFalseClass, "|", (VALUE(*)())nil_or, 1);
    rb_define_method(rb_cFalseClass, "^", (VALUE(*)())nil_or, 1);
    rb_undef_alloc_func(rb_cFalseClass);
    rb_undef_method(RBASIC(rb_cFalseClass)->klass, "new");
    rb_define_global_const("NIL", Qnil);
    rb_define_global_const("TRUE", Qtrue);
    rb_define_global_const("FALSE", Qfalse);
    rb_cData = rb_define_class("Data", O);
    rb_undef_alloc_func(rb_cData);

    rb_mComparable = rb_define_module("Comparable");
    rb_define_method(rb_mComparable, "==", (VALUE(*)())cmp_equal, 1);
    rb_define_method(rb_mComparable, ">", (VALUE(*)())cmp_gt, 1);
    rb_define_method(rb_mComparable, ">=", (VALUE(*)())cmp_ge, 1);
    rb_define_method(rb_mComparable, "<", (VALUE(*)())cmp_lt, 1);
    rb_define_method(rb_mComparable, "<=", (VALUE(*)())cmp_le, 1);
    rb_define_method(rb_mComparable, "between?", (VALUE(*)())cmp_between, 2);
    rb_define_method(rb_mComparable, "clamp", (VALUE(*)())cmp_clamp, 2);

    rb_cMethod = rb_define_class("Method", O);
    rb_undef_alloc_func(rb_cMethod);
    rb_undef_method(RBASIC(rb_cMethod)->klass, "new");
    rb_define_method(rb_cMethod, "call", (VALUE(*)())method_call_m, -1);
    rb_define_method(rb_cMethod, "===", (VALUE(*)())method_call_m, -1);
    rb_define_method(rb_cMethod, "[]", (VALUE(*)())method_call_m, -1);
    rb_define_method(rb_cMethod, "arity", (VALUE(*)())method_arity_m, 0);
    rb_define_method(rb_cMethod, "name", (VALUE(*)())method_name_m, 0);
    rb_define_method(rb_cMethod, "original_name", (VALUE(*)())method_original_name, 0);
    rb_define_method(rb_cMethod, "owner", (VALUE(*)())method_owner_m, 0);
    rb_define_method(rb_cMethod, "receiver", (VALUE(*)())method_receiver_m, 0);
    rb_define_method(rb_cMethod, "unbind", (VALUE(*)())method_unbind, 0);
    rb_define_method(rb_cMethod, "to_proc", (VALUE(*)())method_to_proc, 0);
    rb_define_method(rb_cMethod, "inspect", (VALUE(*)())method_inspect, 0);
    rb_define_method(rb_cMethod, "to_s", (VALUE(*)())method_inspect, 0);
    rb_define_method(rb_cMethod, "==", (VALUE(*)())method_eq, 1);
    rb_define_method(rb_cMethod, "eql?", (VALUE(*)())method_eq, 1);
    rb_define_method(rb_cMethod, "super_method", (VALUE(*)())method_super_method, 0);
    rb_define_method(rb_cMethod, "source_location", (VALUE(*)())method_source_location, 0);
    rb_define_method(rb_cMethod, "parameters", (VALUE(*)())method_parameters, 0);
    rb_cUnboundMethod = rb_define_class("UnboundMethod", O);
    rb_undef_alloc_func(rb_cUnboundMethod);
    rb_undef_method(RBASIC(rb_cUnboundMethod)->klass, "new");
    rb_define_method(rb_cUnboundMethod, "bind", (VALUE(*)())umethod_bind, 1);
    rb_define_method(rb_cUnboundMethod, "arity", (VALUE(*)())method_arity_m, 0);
    rb_define_method(rb_cUnboundMethod, "name", (VALUE(*)())method_name_m, 0);
    rb_define_method(rb_cUnboundMethod, "original_name", (VALUE(*)())method_original_name, 0);
    rb_define_method(rb_cUnboundMethod, "owner", (VALUE(*)())method_owner_m, 0);
    rb_define_method(rb_cUnboundMethod, "inspect", (VALUE(*)())method_inspect, 0);
    rb_define_method(rb_cUnboundMethod, "to_s", (VALUE(*)())method_inspect, 0);
    rb_define_method(rb_cUnboundMethod, "==", (VALUE(*)())method_eq, 1);
    rb_define_method(rb_cUnboundMethod, "super_method", (VALUE(*)())method_super_method, 0);
    rb_define_method(rb_cUnboundMethod, "source_location", (VALUE(*)())method_source_location, 0);
    rb_define_method(rb_cUnboundMethod, "parameters", (VALUE(*)())method_parameters, 0);

    /* exceções */
    rb_eException = rb_define_class("Exception", O);
    rb_define_singleton_method(rb_eException, "exception", (VALUE(*)())exc_s_exception, -1);
    rb_define_method(rb_eException, "exception", (VALUE(*)())exc_exception, -1);
    rb_define_private_method(rb_eException, "initialize", (VALUE(*)())exc_initialize, -1);
    rb_define_method(rb_eException, "==", (VALUE(*)())exc_equal, 1);
    rb_define_method(rb_eException, "to_s", (VALUE(*)())exc_to_s, 0);
    rb_define_method(rb_eException, "message", (VALUE(*)())exc_message, 0);
    rb_define_method(rb_eException, "full_message", (VALUE(*)())exc_full_message, -1);
    rb_define_method(rb_eException, "inspect", (VALUE(*)())exc_inspect, 0);
    rb_define_method(rb_eException, "backtrace", (VALUE(*)())exc_backtrace, 0);
    rb_define_method(rb_eException, "backtrace_locations", (VALUE(*)())exc_backtrace_locations, 0);
    rb_define_method(rb_eException, "set_backtrace", (VALUE(*)())exc_set_backtrace, 1);
    rb_define_method(rb_eException, "cause", (VALUE(*)())exc_cause, 0);
    rb_eSystemExit = rb_define_class("SystemExit", rb_eException);
    rb_define_private_method(rb_eSystemExit, "initialize", (VALUE(*)())exit_initialize, -1);
    rb_define_method(rb_eSystemExit, "status", (VALUE(*)())exit_status, 0);
    rb_define_method(rb_eSystemExit, "success?", (VALUE(*)())exit_success_p, 0);
    rb_eFatal = rb_define_class("fatal", rb_eException);
    rb_eSignal = rb_define_class("SignalException", rb_eException);
    rb_eInterrupt = rb_define_class("Interrupt", rb_eSignal);
    rb_eStandardError = rb_define_class("StandardError", rb_eException);
    rb_eTypeError = rb_define_class("TypeError", rb_eStandardError);
    rb_eArgError = rb_define_class("ArgumentError", rb_eStandardError);
    rb_eIndexError = rb_define_class("IndexError", rb_eStandardError);
    rb_eKeyError = rb_define_class("KeyError", rb_eIndexError);
    rb_define_private_method(rb_eKeyError, "initialize", (VALUE(*)())key_err_initialize, -1);
    rb_define_method(rb_eKeyError, "receiver", (VALUE(*)())name_err_receiver, 0);
    rb_define_method(rb_eKeyError, "key", (VALUE(*)())key_err_key, 0);
    rb_eRangeError = rb_define_class("RangeError", rb_eStandardError);
    rb_eStopIteration = rb_define_class("StopIteration", rb_eIndexError);
    rb_define_method(rb_eStopIteration, "result", (VALUE(*)())stopiter_result, 0);
    rb13_eClosedQueueError = rb_define_class("ClosedQueueError", rb_eStopIteration);
    rb_eScriptError = rb_define_class("ScriptError", rb_eException);
    rb_eSyntaxError = rb_define_class("SyntaxError", rb_eScriptError);
    rb_eLoadError = rb_define_class("LoadError", rb_eScriptError);
    rb_define_method(rb_eLoadError, "path", (VALUE(*)())load_err_path, 0);
    rb_eNotImpError = rb_define_class("NotImplementedError", rb_eScriptError);
    rb_eNameError = rb_define_class("NameError", rb_eStandardError);
    rb_define_private_method(rb_eNameError, "initialize", (VALUE(*)())name_err_initialize, -1);
    rb_define_method(rb_eNameError, "name", (VALUE(*)())name_err_name, 0);
    rb_define_method(rb_eNameError, "receiver", (VALUE(*)())name_err_receiver, 0);
    rb_define_method(rb_eNameError, "local_variables", (VALUE(*)())name_err_local_variables, 0);
    rb_cNameErrorMesg = rb_define_class_under(rb_eNameError, "message", O);
    rb_eNoMethodError = rb_define_class("NoMethodError", rb_eNameError);
    rb_define_private_method(rb_eNoMethodError, "initialize", (VALUE(*)())nometh_err_initialize, -1);
    rb_define_method(rb_eNoMethodError, "args", (VALUE(*)())nometh_err_args, 0);
    rb_define_method(rb_eNoMethodError, "private_call?", (VALUE(*)())nometh_err_private_call, 0);
    rb_eRuntimeError = rb_define_class("RuntimeError", rb_eStandardError);
    rb_eFrozenError = rb_define_class("FrozenError", rb_eRuntimeError);
    rb_define_private_method(rb_eFrozenError, "initialize", (VALUE(*)())frozen_err_initialize, -1);
    rb_define_method(rb_eFrozenError, "receiver", (VALUE(*)())name_err_receiver, 0);
    rb_eSecurityError = rb_define_class("SecurityError", rb_eException);
    rb_eNoMemError = rb_define_class("NoMemoryError", rb_eException);
    rb_eEncodingError = rb_define_class("EncodingError", rb_eStandardError);
    rb_eEncCompatError = rb_define_class_under(rb_cObject, "CompatibilityError", rb_eEncodingError);
    rb_eIOError = rb_define_class("IOError", rb_eStandardError);
    rb_eEOFError = rb_define_class("EOFError", rb_eIOError);
    rb_eLocalJumpError = rb_define_class("LocalJumpError", rb_eStandardError);
    rb_define_method(rb_eLocalJumpError, "reason", (VALUE(*)())localjump_reason, 0);
    rb_define_method(rb_eLocalJumpError, "exit_value", (VALUE(*)())localjump_exit_value, 0);
    rb_eSysStackError = rb_define_class("SystemStackError", rb_eException);
    rb_eThreadError = rb_define_class("ThreadError", rb_eStandardError);
    rb13_eFiberError = rb_define_class("FiberError", rb_eStandardError);
    rb_eZeroDivError = rb_define_class("ZeroDivisionError", rb_eStandardError);
    rb_eFloatDomainError = rb_define_class("FloatDomainError", rb_eRangeError);
    rb_eRegexpError = rb_define_class("RegexpError", rb_eStandardError);
    rb13_eUncaughtThrow = rb_define_class("UncaughtThrowError", rb_eArgError);
    rb_define_private_method(rb13_eUncaughtThrow, "initialize", (VALUE(*)())uncaught_init, -1);
    rb_define_method(rb13_eUncaughtThrow, "tag", (VALUE(*)())uncaught_tag, 0);
    rb_define_method(rb13_eUncaughtThrow, "value", (VALUE(*)())uncaught_value, 0);
    rb_define_method(rb13_eUncaughtThrow, "to_s", (VALUE(*)())uncaught_to_s, 0);
    rb_eSystemCallError = rb_define_class("SystemCallError", rb_eStandardError);
    rb_define_private_method(rb_eSystemCallError, "initialize", (VALUE(*)())syserr_initialize, -1);
    rb_define_method(rb_eSystemCallError, "errno", (VALUE(*)())syserr_errno, 0);
    rb_define_singleton_method(rb_eSystemCallError, "===", (VALUE(*)())syserr_eqq, 1);
    init_errno();
    /* Encoding::CompatibilityError vive sob Encoding; o init de strings move a constante */
    rb_const_remove(rb_cObject, rb_intern("CompatibilityError"));
}
VALUE rb_const_remove(VALUE mod, ID id);
