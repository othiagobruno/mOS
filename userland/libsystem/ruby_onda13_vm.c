/*
 * mOS libSystem — Ruby.framework (onda 13): núcleo da VM. Threads e GVL, símbolos e IDs (os IDs < 128 são os
 * operadores de um caractere, como no Ruby, para rb_funcall(x, '+', 1, y) funcionar), classes, módulos,
 * singleton/metaclasses, include/extend/prepend por iclass, tabelas de métodos com cache global, despacho
 * (cfunc com aridade fixa, -1 e -2; métodos Ruby; leitores/escritores de atributo; define_method), method_missing,
 * frames, tags de salto (_setjmp/_longjmp), exceções, rb_protect/rb_ensure/rb_rescue2, catch/throw, blocos
 * (nó Ruby, função C, Proc e Symbol#to_proc), Proc, e as variáveis (instância, classe, constantes com autoload,
 * globais com getter/setter).
 */
#include "ruby_onda13.h"

/* ------------------------------------------------------------------ thread principal e GVL */
static rb13_thread_t main_thread;
rb13_thread_t *rb13_th, *rb13_main_th, *rb13_threads;
static rb13_mutex_t gvl_m;
static rb13_cond_t gvl_c;
static int gvl_owned, gvl_inited;
static rb13_thread_t *gvl_reserved;
static int gvl_waiting;      /* threads paradas esperando o GVL */
static unsigned long gvl_gen; /* cresce a cada posse do GVL */
static int vm_ready;
int rb13_ready(void) { return vm_ready; }
VALUE rb13_top_self;
static long tag_serial = 1;
VALUE rb13_new_tag_id(void) { return LONG2FIX(++tag_serial); }

static void gvl_init(void) {
    if (gvl_inited) return;
    pthread_mutex_init(&gvl_m, NULL);
    pthread_cond_init(&gvl_c, NULL);
    gvl_inited = 1;
}
static rb13_thread_t *thread_of_pthread(void) {
    rb13_pthread_t me = pthread_self();
    for (rb13_thread_t *t = rb13_threads; t; t = t->next)
        if (t->status != 2 && pthread_equal(t->pth, me)) return t;
    return NULL;
}
void rb13_gvl_release(void) {
    rb13_thread_t *t = rb13_th;
    if (!t) return;
    volatile VALUE here = 0;
    _setjmp(t->regs);
    t->stack_saved = (void *)&here;
    pthread_mutex_lock(&gvl_m);
    gvl_owned = 0;
    pthread_cond_broadcast(&gvl_c);
    pthread_mutex_unlock(&gvl_m);
}
void rb13_gvl_acquire_as(rb13_thread_t *me) {
    pthread_mutex_lock(&gvl_m);
    while (gvl_owned || (gvl_reserved && gvl_reserved != me)) {
        gvl_waiting++;
        pthread_cond_wait(&gvl_c, &gvl_m);
        gvl_waiting--;
    }
    gvl_owned = 1;
    gvl_gen++;
    if (gvl_reserved == me) gvl_reserved = NULL;
    pthread_cond_broadcast(&gvl_c);   /* acorda quem cedeu a vez (rb13_gvl_yield) */
    pthread_mutex_unlock(&gvl_m);
    rb13_th = me;
}
int rb13_gvl_waiters(void) { return gvl_waiting; }
/* fatia de tempo: cede o GVL se alguém espera e só volta depois que outra thread o pegou */
void rb13_gvl_yield(void) {
    rb13_thread_t *me = rb13_th;
    if (!me || !gvl_waiting) return;
    volatile VALUE here = 0;
    _setjmp(me->regs);
    me->stack_saved = (void *)&here;
    pthread_mutex_lock(&gvl_m);
    unsigned long gen = gvl_gen;
    gvl_owned = 0;
    pthread_cond_broadcast(&gvl_c);
    while (gvl_waiting > 0 && gvl_gen == gen && !gvl_reserved) pthread_cond_wait(&gvl_c, &gvl_m);
    while (gvl_owned || (gvl_reserved && gvl_reserved != me)) {
        gvl_waiting++;
        pthread_cond_wait(&gvl_c, &gvl_m);
        gvl_waiting--;
    }
    gvl_owned = 1;
    gvl_gen++;
    if (gvl_reserved == me) gvl_reserved = NULL;
    pthread_cond_broadcast(&gvl_c);
    pthread_mutex_unlock(&gvl_m);
    rb13_th = me;
}
/* filho do fork: só a thread que chamou continua; as travas voltam ao estado inicial */
void rb13_vm_atfork(void) {
    pthread_mutex_init(&gvl_m, NULL);
    pthread_cond_init(&gvl_c, NULL);
    gvl_owned = 1;
    gvl_waiting = 0;
    gvl_reserved = NULL;
}
void rb13_gvl_acquire(void) {
    rb13_thread_t *me = thread_of_pthread();
    if (!me) me = rb13_main_th;
    rb13_gvl_acquire_as(me);
}
/* entrega o GVL a uma thread específica (troca de fibra) e espera a vez de volta */
void rb13_gvl_handoff(rb13_thread_t *to) {
    rb13_thread_t *me = rb13_th;
    volatile VALUE here = 0;
    _setjmp(me->regs);
    me->stack_saved = (void *)&here;
    pthread_mutex_lock(&gvl_m);
    gvl_reserved = to;
    gvl_owned = 0;
    pthread_cond_broadcast(&gvl_c);
    pthread_mutex_unlock(&gvl_m);
}
void rb13_gvl_reserve_wait(rb13_thread_t *me) { rb13_gvl_acquire_as(me); }
int ruby_native_thread_p(void) { return thread_of_pthread() != NULL; }
void *rb_thread_call_without_gvl(void *(*func)(void *), void *data1, void (*ubf)(void *), void *data2) {
    (void)ubf; (void)data2;
    rb13_gvl_release();
    void *r = func(data1);
    rb13_gvl_acquire();
    return r;
}
void *rb_thread_call_without_gvl2(void *(*func)(void *), void *data1, void (*ubf)(void *), void *data2) {
    return rb_thread_call_without_gvl(func, data1, ubf, data2);
}
void *rb_thread_call_with_gvl(void *(*func)(void *), void *data1) {
    rb13_thread_t *me = thread_of_pthread();
    if (!me) {
        rb13_io_write_fd(2, "[BUG] rb_thread_call_with_gvl() is called by non-ruby thread\n", 61);
        abort();
    }
    if (rb13_th == me && gvl_owned) return func(data1);
    rb13_gvl_acquire_as(me);
    void *r = func(data1);
    rb13_gvl_release();
    return r;
}

/* ------------------------------------------------------------------ frames */
void rb13_push_frame(rb13_frame_t *f, VALUE self, ID mid, int flags) {
    rb13_frame_t *p = rb13_th->cfp;
    memset(f, 0, sizeof *f);
    f->prev = p;
    f->self = self;
    f->mid = mid;
    f->flags = flags;
    f->lastline = Qnil;
    f->backref = Qnil;
    if (p) { f->file = p->file; f->line = p->line; f->cref = p->cref; }
    f->tag = rb13_new_tag_id();
    rb13_th->cfp = f;
}
void rb13_pop_frame(rb13_frame_t *f) { rb13_th->cfp = f->prev; }
VALUE rb13_cur_self(void) { return rb13_th && rb13_th->cfp ? rb13_th->cfp->self : rb13_top_self; }
const char *rb13_cur_file(void) {
    for (rb13_frame_t *f = rb13_th ? rb13_th->cfp : NULL; f; f = f->prev) if (f->file) return f->file;
    return rb13_script_name ? rb13_script_name : "-";
}
int rb13_cur_line(void) {
    for (rb13_frame_t *f = rb13_th ? rb13_th->cfp : NULL; f; f = f->prev) if (f->file) return f->line;
    return 0;
}
const char *rb_sourcefile(void) { return rb13_cur_file(); }
int rb_sourceline(void) { return rb13_cur_line(); }

/* ------------------------------------------------------------------ símbolos */
typedef struct { const char *p; long n; } symkey;
typedef struct { char *name; long len; int enc; VALUE str; symkey *key; } symrec;
static symrec *syms;
static long nsyms, csyms;
static st_table *symtab;
static int symkey_cmp(st_data_t a, st_data_t b) {
    const symkey *x = (const symkey *)a, *y = (const symkey *)b;
    return x->n != y->n || memcmp(x->p, y->p, (size_t)x->n);
}
static st_index_t symkey_hash(st_data_t a) { const symkey *x = (const symkey *)a; return st_hash(x->p, (size_t)x->n, 7); }
static const struct st_hash_type symkey_type = {symkey_cmp, symkey_hash};
static const char op1[] = "+-*/%<>!~^&|`";
static int name_scope(const char *p, long n) {
    if (n == 0) return IDS_JUNK;
    if (p[0] == '$') return IDS_GLOBAL;
    if (p[0] == '@') return (n > 1 && p[1] == '@') ? IDS_CLASS : IDS_INSTANCE;
    unsigned char c = (unsigned char)p[0];
    int ident = (c == '_' || ((c | 32) >= 'a' && (c | 32) <= 'z') || c >= 0x80);
    if (!ident) return IDS_JUNK;
    for (long i = 1; i < n; i++) {
        unsigned char d = (unsigned char)p[i];
        if (!(d == '_' || ((d | 32) >= 'a' && (d | 32) <= 'z') || (d >= '0' && d <= '9') || d >= 0x80)) {
            if (i == n - 1 && d == '=') return IDS_ATTRSET;
            if (i == n - 1 && (d == '?' || d == '!')) return IDS_JUNK;
            return IDS_JUNK;
        }
    }
    if (c >= 'A' && c <= 'Z') return IDS_CONST;
    return IDS_LOCAL;
}
static int str_ascii_only(const char *p, long n) {
    for (long i = 0; i < n; i++) if ((unsigned char)p[i] >= 0x80) return 0;
    return 1;
}
ID rb_intern3(const char *p, long n, rb_encoding *enc) {
    if (n == 1 && strchr(op1, p[0]) && p[0]) return (ID)(unsigned char)p[0];
    if (!symtab) symtab = st_init_table(&symkey_type);
    symkey k = {p, n};
    st_data_t idx;
    if (st_lookup(symtab, (st_data_t)&k, &idx)) return (ID)idx;
    if (nsyms == csyms) { csyms = csyms ? csyms * 2 : 1024; syms = realloc(syms, sizeof(symrec) * (size_t)csyms); }
    symrec *r = &syms[nsyms];
    r->name = malloc((size_t)n + 1);
    memcpy(r->name, p, (size_t)n);
    r->name[n] = 0;
    r->len = n;
    r->enc = str_ascii_only(p, n) ? ENCI_USASCII : (enc ? rb_enc_to_index(enc) : ENCI_UTF8);
    r->str = 0;
    r->key = malloc(sizeof(symkey));
    r->key->p = r->name;
    r->key->n = n;
    ID id = ((ID)(nsyms + 256) << 4) | ((ID)name_scope(p, n) << 1) | 1;
    nsyms++;
    st_insert(symtab, (st_data_t)r->key, (st_data_t)id);
    return id;
}
ID rb_intern2(const char *p, long n) { return rb_intern3(p, n, NULL); }
ID rb_intern(const char *p) { return rb_intern2(p, (long)strlen(p)); }
ID rb_intern_str(VALUE s) { return rb_intern3(RSTRING_PTR(s), RSTRING_LEN(s), rb_enc_get(s)); }
static symrec *sym_rec(ID id) {
    if (id < 128) return NULL;
    long i = (long)(id >> 4) - 256;
    if (i < 0 || i >= nsyms) return NULL;
    return &syms[i];
}
static char opnames[128][2];
const char *rb_id2name(ID id) {
    if (id < 128) {
        if (!strchr(op1, (int)id) || !id) return NULL;
        opnames[id][0] = (char)id;
        return opnames[id];
    }
    symrec *r = sym_rec(id);
    return r ? r->name : NULL;
}
long rb13_id_len(ID id) {
    if (id < 128) return 1;
    symrec *r = sym_rec(id);
    return r ? r->len : 0;
}
VALUE rb_id2str(ID id) {
    if (id < 128) {
        static VALUE opstr[128];
        if (!rb_id2name(id)) return Qfalse;
        if (!opstr[id]) { opstr[id] = rb_str_freeze(rb_usascii_str_new(rb_id2name(id), 1)); rb_gc_register_mark_object(opstr[id]); }
        return opstr[id];
    }
    symrec *r = sym_rec(id);
    if (!r) return Qfalse;
    if (!r->str) {
        r->str = rb13_str_new_enc_idx(r->name, r->len, r->enc);
        rb_str_freeze(r->str);
    }
    return r->str;
}
VALUE rb_id2sym(ID id) { return (VALUE)((id << 8) | 0x0c); }
ID rb_sym2id(VALUE sym) {
    if (!STATIC_SYM_P(sym)) rb_raise(rb_eTypeError, "wrong argument type %s (expected Symbol)", rb_obj_classname(sym));
    return (ID)(sym >> 8);
}
VALUE rb_sym2str(VALUE sym) { return rb_id2str(rb_sym2id(sym)); }
VALUE rb_sym_to_s(VALUE sym) { return rb_str_dup(rb_sym2str(sym)); }
int rb13_id_scope(ID id) {
    if (id < 128) return IDS_JUNK;
    return (int)((id >> 1) & 7);
}
int rb_is_const_id(ID id) { return rb13_id_scope(id) == IDS_CONST; }
int rb_is_instance_id(ID id) { return rb13_id_scope(id) == IDS_INSTANCE; }
int rb_is_class_id(ID id) { return rb13_id_scope(id) == IDS_CLASS; }
int rb_is_global_id(ID id) { return rb13_id_scope(id) == IDS_GLOBAL; }
int rb_is_local_id(ID id) { return rb13_id_scope(id) == IDS_LOCAL; }
int rb_is_attrset_id(ID id) { return rb13_id_scope(id) == IDS_ATTRSET; }
int rb_is_junk_id(ID id) { return rb13_id_scope(id) == IDS_JUNK; }
ID rb_id_attrset(ID id) {
    const char *n = rb_id2name(id);
    if (!n) rb_name_error(id, "cannot make unknown type ID %d:%"PRIdPTR" attrset", 0, (intptr_t)id);
    int sc = rb13_id_scope(id);
    if (sc == IDS_ATTRSET) return id;
    long len = rb13_id_len(id);
    char buf[256], *b = len + 2 <= (long)sizeof buf ? buf : malloc((size_t)len + 2);
    memcpy(b, n, (size_t)len);
    b[len] = '=';
    ID r = rb_intern2(b, len + 1);
    if (b != buf) free(b);
    return r;
}
static int sym_exists(const char *p, long n, ID *out) {
    if (n == 1 && p[0] && strchr(op1, p[0])) { *out = (ID)(unsigned char)p[0]; return 1; }
    if (!symtab) return 0;
    symkey k = {p, n};
    st_data_t idx;
    if (!st_lookup(symtab, (st_data_t)&k, &idx)) return 0;
    *out = (ID)idx;
    return 1;
}
ID rb_check_id(volatile VALUE *namep) {
    VALUE n = *namep;
    if (SYMBOL_P(n)) return rb_sym2id(n);
    if (!STRING_P(n)) {
        VALUE s = rb_check_string_type(n);
        if (NIL_P(s)) rb_raise(rb_eTypeError, "%s is not a symbol nor a string", RSTRING_PTR(rb_inspect(n)));
        *namep = n = s;
    }
    ID id;
    return sym_exists(RSTRING_PTR(n), RSTRING_LEN(n), &id) ? id : 0;
}
ID rb_check_id_cstr(const char *p, long n, rb_encoding *enc) {
    (void)enc;
    ID id;
    return sym_exists(p, n, &id) ? id : 0;
}
VALUE rb_check_symbol(volatile VALUE *namep) {
    ID id = rb_check_id(namep);
    return id ? rb_id2sym(id) : Qnil;
}
VALUE rb_check_symbol_cstr(const char *p, long n, rb_encoding *enc) {
    ID id = rb_check_id_cstr(p, n, enc);
    return id ? rb_id2sym(id) : Qnil;
}
ID rb_to_id(VALUE v) {
    if (SYMBOL_P(v)) return rb_sym2id(v);
    VALUE s = rb_check_string_type(v);
    if (NIL_P(s)) rb_raise(rb_eTypeError, "%s is not a symbol nor a string", RSTRING_PTR(rb_inspect(v)));
    return rb_intern_str(s);
}
VALUE rb_to_symbol(VALUE v) { return rb_id2sym(rb_to_id(v)); }
VALUE rb_str_intern(VALUE s) { return rb_id2sym(rb_intern_str(s)); }
VALUE rb_sym_all_symbols(void) {
    VALUE a = rb_ary_new_capa(nsyms);
    for (long i = 0; i < nsyms; i++) rb_ary_push(a, rb_id2sym(((ID)(i + 256) << 4) | ((ID)name_scope(syms[i].name, syms[i].len) << 1) | 1));
    return a;
}
int rb_enc_symname2_p(const char *p, long n, rb_encoding *enc) {
    (void)enc;
    if (n <= 0) return 0;
    static const char *ops[] = {"+", "-", "*", "/", "%", "**", "==", "===", "!=", "=~", "!~", "<=>", "<", "<=", ">",
                                ">=", "<<", ">>", "!", "~", "^", "&", "|", "[]", "[]=", "+@", "-@", "`", 0};
    for (int i = 0; ops[i]; i++) if ((long)strlen(ops[i]) == n && !memcmp(ops[i], p, (size_t)n)) return 1;
    long i = 0;
    if (p[0] == '$') {
        if (n == 2 && strchr("~*$?!@/\\;,.=:<>\"&`'+0123456789_", p[1])) return 1;
        i = 1;
    } else if (p[0] == '@') {
        i = (n > 1 && p[1] == '@') ? 2 : 1;
    }
    if (i >= n) return 0;
    unsigned char c = (unsigned char)p[i];
    if (!(c == '_' || ((c | 32) >= 'a' && (c | 32) <= 'z') || c >= 0x80)) return 0;
    for (i++; i < n; i++) {
        unsigned char d = (unsigned char)p[i];
        if (d == '_' || ((d | 32) >= 'a' && (d | 32) <= 'z') || (d >= '0' && d <= '9') || d >= 0x80) continue;
        if (i == n - 1 && (d == '?' || d == '!' || d == '=') && p[0] != '$' && p[0] != '@') return 1;
        return 0;
    }
    return 1;
}
int rb_enc_symname_p(const char *p, rb_encoding *enc) { return rb_enc_symname2_p(p, (long)strlen(p), enc); }
int rb_symname_p(const char *p) { return rb_enc_symname_p(p, NULL); }

/* IDs fixos */
ID rb13_id_initialize, rb13_id_to_s, rb13_id_inspect, rb13_id_call, rb13_id_each, rb13_id_eq, rb13_id_eqq, rb13_id_eql,
    rb13_id_hash, rb13_id_cmp, rb13_id_to_str, rb13_id_to_ary, rb13_id_to_a, rb13_id_to_i, rb13_id_to_int, rb13_id_to_f,
    rb13_id_to_hash, rb13_id_to_proc, rb13_id_to_sym, rb13_id_method_missing, rb13_id_respond_to,
    rb13_id_respond_to_missing, rb13_id_coerce, rb13_id_mesg, rb13_id_bt, rb13_id_cause, rb13_id_new, rb13_id_lt,
    rb13_id_gt, rb13_id_le, rb13_id_ge, rb13_id_plus, rb13_id_minus, rb13_id_mul, rb13_id_div, rb13_id_mod, rb13_id_aref,
    rb13_id_aset, rb13_id_succ, rb13_id_inherited, rb13_id_included, rb13_id_extended, rb13_id_method_added,
    rb13_id_const_missing, rb13_id_name, rb13_id_message, rb13_id_exception, rb13_id_backtrace, rb13_id_to_r,
    rb13_id_lshift, rb13_id_initialize_copy, rb13_id_status, rb13_id_errno, rb13_id_key, rb13_id_receiver,
    rb13_id_args, rb13_id_result, rb13_id_divmod, rb13_id_pow, rb13_id_uminus, rb13_id_not, rb13_id_neq, rb13_id_match,
    rb13_id_prepended, rb13_id_singleton_method_added, rb13_id_path, rb13_id_size, rb13_id_keys, rb13_id_fdiv,
    rb13_id_quo, rb13_id_and, rb13_id_or, rb13_id_xor, rb13_id_rshift, rb13_id_abs, rb13_id_zero_p, rb13_id_negative_p,
    rb13_id_floor, rb13_id_ceil, rb13_id_round, rb13_id_truncate, rb13_id_numerator, rb13_id_denominator, rb13_id_real,
    rb13_id_imag, rb13_id_freeze, rb13_id_dup, rb13_id_clone, rb13_id_write, rb13_id_puts, rb13_id_print, rb13_id_read,
    rb13_id_gets, rb13_id_flush, rb13_id_close, rb13_id_next, rb13_id_yield, rb13_id_tilde, rb13_id_lambda;
static void init_ids(void) {
#define I(v, s) v = rb_intern(s)
    I(rb13_id_initialize, "initialize"); I(rb13_id_to_s, "to_s"); I(rb13_id_inspect, "inspect"); I(rb13_id_call, "call");
    I(rb13_id_each, "each"); I(rb13_id_eq, "=="); I(rb13_id_eqq, "==="); I(rb13_id_eql, "eql?"); I(rb13_id_hash, "hash");
    I(rb13_id_cmp, "<=>"); I(rb13_id_to_str, "to_str"); I(rb13_id_to_ary, "to_ary"); I(rb13_id_to_a, "to_a");
    I(rb13_id_to_i, "to_i"); I(rb13_id_to_int, "to_int"); I(rb13_id_to_f, "to_f"); I(rb13_id_to_hash, "to_hash");
    I(rb13_id_to_proc, "to_proc"); I(rb13_id_to_sym, "to_sym"); I(rb13_id_method_missing, "method_missing");
    I(rb13_id_respond_to, "respond_to?"); I(rb13_id_respond_to_missing, "respond_to_missing?");
    I(rb13_id_coerce, "coerce"); I(rb13_id_mesg, "mesg"); I(rb13_id_bt, "bt"); I(rb13_id_cause, "cause");
    I(rb13_id_new, "new"); I(rb13_id_lt, "<"); I(rb13_id_gt, ">"); I(rb13_id_le, "<="); I(rb13_id_ge, ">=");
    I(rb13_id_plus, "+"); I(rb13_id_minus, "-"); I(rb13_id_mul, "*"); I(rb13_id_div, "/"); I(rb13_id_mod, "%");
    I(rb13_id_aref, "[]"); I(rb13_id_aset, "[]="); I(rb13_id_succ, "succ"); I(rb13_id_inherited, "inherited");
    I(rb13_id_included, "included"); I(rb13_id_extended, "extended"); I(rb13_id_method_added, "method_added");
    I(rb13_id_const_missing, "const_missing"); I(rb13_id_name, "name"); I(rb13_id_message, "message");
    I(rb13_id_exception, "exception"); I(rb13_id_backtrace, "backtrace"); I(rb13_id_to_r, "to_r");
    I(rb13_id_lshift, "<<"); I(rb13_id_initialize_copy, "initialize_copy"); I(rb13_id_status, "status");
    I(rb13_id_errno, "errno"); I(rb13_id_key, "key"); I(rb13_id_receiver, "receiver"); I(rb13_id_args, "args");
    I(rb13_id_result, "result"); I(rb13_id_divmod, "divmod"); I(rb13_id_pow, "**"); I(rb13_id_uminus, "-@");
    I(rb13_id_not, "!"); I(rb13_id_neq, "!="); I(rb13_id_match, "=~"); I(rb13_id_prepended, "prepended");
    I(rb13_id_singleton_method_added, "singleton_method_added"); I(rb13_id_path, "path"); I(rb13_id_size, "size");
    I(rb13_id_keys, "keys"); I(rb13_id_fdiv, "fdiv"); I(rb13_id_quo, "quo"); I(rb13_id_and, "&"); I(rb13_id_or, "|");
    I(rb13_id_xor, "^"); I(rb13_id_rshift, ">>"); I(rb13_id_abs, "abs"); I(rb13_id_zero_p, "zero?");
    I(rb13_id_negative_p, "negative?"); I(rb13_id_floor, "floor"); I(rb13_id_ceil, "ceil"); I(rb13_id_round, "round");
    I(rb13_id_truncate, "truncate"); I(rb13_id_numerator, "numerator"); I(rb13_id_denominator, "denominator");
    I(rb13_id_real, "real"); I(rb13_id_imag, "imaginary"); I(rb13_id_freeze, "freeze"); I(rb13_id_dup, "dup");
    I(rb13_id_clone, "clone"); I(rb13_id_write, "write"); I(rb13_id_puts, "puts"); I(rb13_id_print, "print");
    I(rb13_id_read, "read"); I(rb13_id_gets, "gets"); I(rb13_id_flush, "flush"); I(rb13_id_close, "close");
    I(rb13_id_next, "next"); I(rb13_id_yield, "yield"); I(rb13_id_tilde, "~"); I(rb13_id_lambda, "lambda");
#undef I
}

/* ------------------------------------------------------------------ classes */
VALUE rb_cBasicObject, rb_cObject, rb_cModule, rb_cClass, rb_mKernel;
static VALUE *allclasses;
static long nclasses, cclasses;
static rclass_ext *ext_of(VALUE k) {
    if (!RCLASS_EXT(k)) RCLASS(k)->ext = calloc(1, sizeof(rclass_ext));
    return RCLASS_EXT(k);
}
static st_table *m_tbl_of(VALUE k) {
    rclass_ext *x = ext_of(k);
    if (!x->m_tbl) x->m_tbl = st_init_numtable();
    return x->m_tbl;
}
VALUE rb13_class_boot(VALUE super, int type) {
    VALUE k = rb13_newobj(rb_cClass, (VALUE)type);
    RCLASS(k)->super = super;
    rclass_ext *x = ext_of(k);
    x->path = Qnil;
    x->attached = Qnil;
    x->origin = 0;
    x->subclasses = 0;
    if (nclasses == cclasses) { cclasses = cclasses ? cclasses * 2 : 256; allclasses = realloc(allclasses, sizeof(VALUE) * (size_t)cclasses); }
    allclasses[nclasses++] = k;
    return k;
}
VALUE rb13_iclass_module(VALUE ic) { return RCLASS_EXT(ic)->attached; }
static int is_origin(VALUE k) { return BUILTIN_TYPE(k) == T_ICLASS && (RBASIC(k)->flags & RCLASS_ORIGIN_FLAG); }
static VALUE make_metaclass(VALUE klass) {
    VALUE super = RCLASS_SUPER_RAW(klass);
    while (super && BUILTIN_TYPE(super) == T_ICLASS) super = RCLASS_SUPER_RAW(super);
    VALUE msuper = super ? rb_singleton_class(super) : rb_cClass;
    VALUE meta = rb13_class_boot(msuper, T_CLASS);
    RBASIC(meta)->flags |= FL_SINGLETON;
    RCLASS_EXT(meta)->attached = klass;
    RBASIC(klass)->klass = meta;
    RBASIC(meta)->klass = rb_cClass;
    return meta;
}
VALUE rb_singleton_class(VALUE obj) {
    if (SPECIAL_CONST_P(obj)) {
        if (obj == Qnil) return rb_cNilClass;
        if (obj == Qtrue) return rb_cTrueClass;
        if (obj == Qfalse) return rb_cFalseClass;
        rb_raise(rb_eTypeError, "can't define singleton");
    }
    int t = BUILTIN_TYPE(obj);
    if (t == T_FLOAT || t == T_BIGNUM || t == T_SYMBOL) rb_raise(rb_eTypeError, "can't define singleton");
    VALUE k = RBASIC(obj)->klass;
    if (k && (RBASIC(k)->flags & FL_SINGLETON) && RCLASS_EXT(k)->attached == obj) return k;
    if (t == T_CLASS && !(RBASIC(obj)->flags & FL_SINGLETON)) return make_metaclass(obj);
    VALUE s = rb13_class_boot(k, T_CLASS);
    RBASIC(s)->flags |= FL_SINGLETON;
    RCLASS_EXT(s)->attached = obj;
    if (t == T_CLASS) {
        /* metaclasse de metaclasse */
        VALUE sup = RCLASS_SUPER_RAW(obj);
        RCLASS(s)->super = sup ? rb_singleton_class(sup) : rb_cClass;
    }
    RBASIC(obj)->klass = s;
    if (OBJ_FROZEN(obj)) RBASIC(s)->flags |= FL_FREEZE;
    return s;
}
void rb_singleton_class_attached(VALUE klass, VALUE obj) {
    if (RBASIC(klass)->flags & FL_SINGLETON) ext_of(klass)->attached = obj;
}
VALUE rb13_singleton_attached(VALUE klass) {
    return (RBASIC(klass)->flags & FL_SINGLETON) ? RCLASS_EXT(klass)->attached : Qnil;
}
void rb_freeze_singleton_class(VALUE x) {
    if (SPECIAL_CONST_P(x)) return;
    VALUE k = RBASIC(x)->klass;
    if (k && (RBASIC(k)->flags & FL_SINGLETON) && RCLASS_EXT(k)->attached == x) RBASIC(k)->flags |= FL_FREEZE;
}
VALUE rb_class_real(VALUE k) {
    while (k && ((RBASIC(k)->flags & FL_SINGLETON) || BUILTIN_TYPE(k) == T_ICLASS)) k = RCLASS_SUPER_RAW(k);
    return k;
}
VALUE rb_obj_class(VALUE obj) { return rb_class_real(rb13_class_of(obj)); }
VALUE rb_class_get_superclass(VALUE klass) { return RCLASS_SUPER_RAW(klass); }
VALUE rb_class_superclass(VALUE klass) {
    VALUE s = RCLASS_SUPER_RAW(klass);
    if (!s) {
        if (klass == rb_cBasicObject) return Qnil;
        rb_raise(rb_eTypeError, "uninitialized class");
    }
    while (s && BUILTIN_TYPE(s) == T_ICLASS) s = RCLASS_SUPER_RAW(s);
    return s ? s : Qnil;
}
void rb_check_inheritable(VALUE super) {
    if (SPECIAL_CONST_P(super) || BUILTIN_TYPE(super) != T_CLASS)
        rb_raise(rb_eTypeError, "superclass must be a Class (%s given)", rb_obj_classname(super));
    if (RBASIC(super)->flags & FL_SINGLETON) rb_raise(rb_eTypeError, "can't make subclass of singleton class");
    if (super == rb_cClass) rb_raise(rb_eTypeError, "can't make subclass of Class");
}
static void add_subclass(VALUE super, VALUE k) {
    rclass_ext *x = ext_of(super);
    if (!x->subclasses) x->subclasses = rb_ary_new();
    rb_ary_push(x->subclasses, k);
}
VALUE rb_class_new(VALUE super) {
    rb_check_inheritable(super);
    VALUE k = rb13_class_boot(super, T_CLASS);
    RCLASS_EXT(k)->allocator = RCLASS_EXT(super)->allocator;
    make_metaclass(k);
    add_subclass(super, k);
    return k;
}
VALUE rb_class_boot(VALUE super) { return rb13_class_boot(super, T_CLASS); }
VALUE rb_module_new(void) {
    VALUE m = rb13_class_boot(0, T_MODULE);
    RBASIC(m)->klass = rb_cModule;
    return m;
}
static void class_inherited(VALUE super, VALUE klass) {
    if (!super) super = rb_cObject;
    rb_funcall(super, rb13_id_inherited, 1, klass);
}
VALUE rb_class_inherited(VALUE super, VALUE klass) { class_inherited(super, klass); return Qnil; }

/* caminho (nome) das classes */
VALUE rb_class_path_cached(VALUE klass) {
    rclass_ext *x = RCLASS_EXT(klass);
    return x && x->path ? x->path : Qnil;
}
VALUE rb_class_path(VALUE klass) {
    VALUE p = rb_class_path_cached(klass);
    if (!NIL_P(p)) return rb_str_dup(p);
    if (RBASIC(klass)->flags & FL_SINGLETON) {
        VALUE a = RCLASS_EXT(klass)->attached;
        VALUE s = rb_str_new_cstr("#<Class:");
        if (!SPECIAL_CONST_P(a) && (BUILTIN_TYPE(a) == T_CLASS || BUILTIN_TYPE(a) == T_MODULE)) rb_str_append(s, rb_class_path(a));
        else rb_str_append(s, rb_any_to_s(a));
        rb_str_cat(s, ">", 1);
        return s;
    }
    return rb_sprintf("#<%s:%p>", BUILTIN_TYPE(klass) == T_MODULE ? "Module" : "Class", (void *)klass);
}
void rb_set_class_path_string(VALUE klass, VALUE under, VALUE name) {
    VALUE p;
    if (!under || under == rb_cObject) p = rb_str_dup(name);
    else {
        VALUE up = rb_class_path_cached(under);
        if (NIL_P(up)) return;   /* sob um anônimo: continua anônimo, como no Ruby */
        p = rb_str_dup(up);
        rb_str_cat(p, "::", 2);
        rb_str_append(p, name);
    }
    ext_of(klass)->path = rb_str_freeze(p);
}
void rb_set_class_path(VALUE klass, VALUE under, const char *name) { rb_set_class_path_string(klass, under, rb_str_new_cstr(name)); }
void rb_name_class(VALUE klass, ID id) { rb_set_class_path_string(klass, rb_cObject, rb_id2str(id)); }
VALUE rb_mod_name(VALUE mod) {
    VALUE p = rb_class_path_cached(mod);
    return NIL_P(p) ? Qnil : rb_str_dup(p);
}
VALUE rb_class_name(VALUE klass) { return rb_class_path(rb_class_real(klass)); }
const char *rb_class2name(VALUE klass) {
    VALUE n = rb_class_name(klass);
    return RSTRING_PTR(n);
}
const char *rb_obj_classname(VALUE obj) { return rb_class2name(rb13_class_of(obj)); }

VALUE rb_define_class_id(ID id, VALUE super) {
    (void)id;
    if (!super) super = rb_cObject;
    return rb_class_new(super);
}
VALUE rb_define_class_id_under(VALUE outer, ID id, VALUE super) {
    int found;
    VALUE k = rb13_const_lookup(outer, id, 0, 0, &found);
    if (found) {
        if (SPECIAL_CONST_P(k) || BUILTIN_TYPE(k) != T_CLASS)
            rb_raise(rb_eTypeError, "%s is not a class (%s)", rb_id2name(id), rb_obj_classname(k));
        if (rb_class_real(RCLASS_SUPER_RAW(k)) != super && super)
            rb_raise(rb_eTypeError, "superclass mismatch for class %s", rb_id2name(id));
        return k;
    }
    if (!super) rb_raise(rb_eArgError, "no super class for `%s'", rb_id2name(id));
    k = rb_class_new(super);
    rb_set_class_path_string(k, outer, rb_id2str(id));
    rb_const_set(outer, id, k);
    class_inherited(super, k);
    return k;
}
VALUE rb_define_class_under(VALUE outer, const char *name, VALUE super) {
    return rb_define_class_id_under(outer, rb_intern(name), super);
}
VALUE rb_define_class(const char *name, VALUE super) { return rb_define_class_under(rb_cObject, name, super); }
VALUE rb_define_module_id(ID id) {
    VALUE m = rb_module_new();
    (void)id;
    return m;
}
VALUE rb_define_module_id_under(VALUE outer, ID id) {
    int found;
    VALUE m = rb13_const_lookup(outer, id, 0, 0, &found);
    if (found) {
        if (SPECIAL_CONST_P(m) || BUILTIN_TYPE(m) != T_MODULE)
            rb_raise(rb_eTypeError, "%s is not a module (%s)", rb_id2name(id), rb_obj_classname(m));
        return m;
    }
    m = rb_module_new();
    rb_set_class_path_string(m, outer, rb_id2str(id));
    rb_const_set(outer, id, m);
    return m;
}
VALUE rb_define_module_under(VALUE outer, const char *name) { return rb_define_module_id_under(outer, rb_intern(name)); }
VALUE rb_define_module(const char *name) { return rb_define_module_under(rb_cObject, name); }

/* include / prepend por iclass */
static VALUE make_iclass(VALUE mod, VALUE super) {
    VALUE ic = rb13_class_boot(super, T_ICLASS);
    RBASIC(ic)->klass = mod;
    rclass_ext *mx = ext_of(mod);
    if (!mx->m_tbl) mx->m_tbl = st_init_numtable();
    if (!mx->const_tbl) mx->const_tbl = st_init_numtable();
    if (!mx->iv_tbl) mx->iv_tbl = st_init_numtable();
    RCLASS_EXT(ic)->m_tbl = mx->m_tbl;
    RCLASS_EXT(ic)->const_tbl = mx->const_tbl;
    RCLASS_EXT(ic)->iv_tbl = mx->iv_tbl;
    RCLASS_EXT(ic)->attached = mod;
    return ic;
}
static unsigned method_serial = 1;
void rb_clear_method_cache_by_class(VALUE klass) { (void)klass; method_serial++; }
static int chain_has_module(VALUE start, VALUE stop, VALUE mod) {
    for (VALUE k = start; k && k != stop; k = RCLASS_SUPER_RAW(k))
        if (BUILTIN_TYPE(k) == T_ICLASS && !is_origin(k) && RCLASS_EXT(k)->attached == mod) return 1;
    return 0;
}
static int include_modules_at(VALUE klass, VALUE at, VALUE mod) {
    int changed = 0;
    VALUE ins = at;
    for (VALUE m = mod; m; m = RCLASS_SUPER_RAW(m)) {
        VALUE real = BUILTIN_TYPE(m) == T_ICLASS ? RCLASS_EXT(m)->attached : m;
        if (BUILTIN_TYPE(m) == T_ICLASS && is_origin(m)) continue;
        if (real == klass) rb_raise(rb_eArgError, "cyclic include detected");
        if (chain_has_module(RCLASS_SUPER_RAW(klass), 0, real) && BUILTIN_TYPE(klass) != T_MODULE) {
            /* já está na cadeia: Ruby não repete o módulo, continua a inserção depois dele */
            continue;
        }
        if (chain_has_module(RCLASS_SUPER_RAW(klass), 0, real)) continue;
        VALUE ic = make_iclass(real, RCLASS_SUPER_RAW(ins));
        RCLASS(ins)->super = ic;
        ins = ic;
        changed = 1;
    }
    method_serial++;
    return changed;
}
void rb_include_module(VALUE klass, VALUE mod) {
    rb13_check_frozen(klass);
    if (SPECIAL_CONST_P(mod) || BUILTIN_TYPE(mod) != T_MODULE)
        rb_raise(rb_eTypeError, "wrong argument type %s (expected Module)", rb_obj_classname(mod));
    VALUE at = RCLASS_EXT(klass) && RCLASS_EXT(klass)->origin ? RCLASS_EXT(klass)->origin : klass;
    include_modules_at(klass, at, mod);
}
void rb_extend_object(VALUE obj, VALUE mod) { rb_include_module(rb_singleton_class(obj), mod); }
static VALUE ensure_origin(VALUE klass) {
    rclass_ext *x = ext_of(klass);
    if (x->origin) return x->origin;
    VALUE o = rb13_class_boot(RCLASS_SUPER_RAW(klass), T_ICLASS);
    RBASIC(o)->flags |= RCLASS_ORIGIN_FLAG;
    RBASIC(o)->klass = klass;
    RCLASS_EXT(o)->m_tbl = m_tbl_of(klass);
    RCLASS_EXT(o)->attached = klass;
    x->m_tbl = st_init_numtable();
    RCLASS(klass)->super = o;
    x->origin = o;
    method_serial++;
    return o;
}
void rb_prepend_module(VALUE klass, VALUE mod) {
    rb13_check_frozen(klass);
    if (SPECIAL_CONST_P(mod) || BUILTIN_TYPE(mod) != T_MODULE)
        rb_raise(rb_eTypeError, "wrong argument type %s (expected Module)", rb_obj_classname(mod));
    ensure_origin(klass);
    /* insere entre a classe e a origem */
    VALUE ins = klass;
    for (VALUE m = mod; m; m = RCLASS_SUPER_RAW(m)) {
        VALUE real = BUILTIN_TYPE(m) == T_ICLASS ? RCLASS_EXT(m)->attached : m;
        if (BUILTIN_TYPE(m) == T_ICLASS && is_origin(m)) continue;
        if (chain_has_module(RCLASS_SUPER_RAW(klass), RCLASS_EXT(klass)->origin, real)) continue;
        VALUE ic = make_iclass(real, RCLASS_SUPER_RAW(ins));
        RCLASS(ins)->super = ic;
        ins = ic;
    }
    method_serial++;
}
VALUE rb13_method_target(VALUE klass) {
    rclass_ext *x = ext_of(klass);
    return x->origin ? x->origin : klass;
}
VALUE rb_mod_ancestors(VALUE mod) {
    VALUE a = rb_ary_new();
    for (VALUE k = mod; k; k = RCLASS_SUPER_RAW(k)) {
        if (BUILTIN_TYPE(k) == T_ICLASS) rb_ary_push(a, RCLASS_EXT(k)->attached);
        else if (!(RBASIC(k)->flags & FL_SINGLETON) || k == mod) {
            if (RCLASS_EXT(k) && RCLASS_EXT(k)->origin) continue;   /* aparece na posição da origem */
            rb_ary_push(a, k);
        } else rb_ary_push(a, k);
    }
    return a;
}
VALUE rb_mod_included_modules(VALUE mod) {
    VALUE a = rb_ary_new();
    for (VALUE k = RCLASS_SUPER_RAW(mod); k; k = RCLASS_SUPER_RAW(k))
        if (BUILTIN_TYPE(k) == T_ICLASS && !is_origin(k)) rb_ary_push(a, RCLASS_EXT(k)->attached);
    return a;
}
VALUE rb_mod_include_p(VALUE mod, VALUE mod2) {
    if (SPECIAL_CONST_P(mod2) || BUILTIN_TYPE(mod2) != T_MODULE)
        rb_raise(rb_eTypeError, "wrong argument type %s (expected Module)", rb_obj_classname(mod2));
    return RB_BOOL(chain_has_module(RCLASS_SUPER_RAW(mod), 0, mod2));
}
VALUE rb_obj_is_kind_of(VALUE obj, VALUE c) {
    if (SPECIAL_CONST_P(c) || (BUILTIN_TYPE(c) != T_CLASS && BUILTIN_TYPE(c) != T_MODULE && BUILTIN_TYPE(c) != T_ICLASS))
        rb_raise(rb_eTypeError, "class or module required");
    for (VALUE k = rb13_class_of(obj); k; k = RCLASS_SUPER_RAW(k)) {
        if (k == c) return Qtrue;
        if (BUILTIN_TYPE(k) == T_ICLASS && RCLASS_EXT(k)->attached == c) return Qtrue;
    }
    return Qfalse;
}
VALUE rb_obj_is_instance_of(VALUE obj, VALUE c) {
    if (SPECIAL_CONST_P(c) || (BUILTIN_TYPE(c) != T_CLASS && BUILTIN_TYPE(c) != T_MODULE))
        rb_raise(rb_eTypeError, "class or module required");
    return RB_BOOL(rb_obj_class(obj) == c);
}
VALUE rb_class_inherited_p(VALUE mod, VALUE arg) {
    if (mod == arg) return Qtrue;
    if (SPECIAL_CONST_P(arg) || (BUILTIN_TYPE(arg) != T_CLASS && BUILTIN_TYPE(arg) != T_MODULE))
        rb_raise(rb_eTypeError, "compared with non class/module");
    for (VALUE k = RCLASS_SUPER_RAW(mod); k; k = RCLASS_SUPER_RAW(k))
        if (k == arg || (BUILTIN_TYPE(k) == T_ICLASS && RCLASS_EXT(k)->attached == arg)) return Qtrue;
    for (VALUE k = RCLASS_SUPER_RAW(arg); k; k = RCLASS_SUPER_RAW(k))
        if (k == mod || (BUILTIN_TYPE(k) == T_ICLASS && RCLASS_EXT(k)->attached == mod)) return Qfalse;
    return Qnil;
}

/* ------------------------------------------------------------------ métodos */
#define MC_SIZE 4096
static struct { VALUE klass; ID mid; unsigned serial; rb_me_t *me; VALUE defc; } mcache[MC_SIZE];
static rb_me_t *lookup_raw(VALUE klass, ID mid, VALUE *defc) {
    for (VALUE k = klass; k; k = RCLASS_SUPER_RAW(k)) {
        rclass_ext *x = RCLASS_EXT(k);
        st_data_t v;
        if (x && x->m_tbl && st_lookup(x->m_tbl, (st_data_t)mid, &v)) {
            if (defc) *defc = k;
            return (rb_me_t *)v;
        }
    }
    return NULL;
}
rb_me_t *rb13_method_entry(VALUE klass, ID mid, VALUE *defc) {
    unsigned h = (unsigned)(((klass >> 3) ^ (mid * 31)) & (MC_SIZE - 1));
    if (mcache[h].klass == klass && mcache[h].mid == mid && mcache[h].serial == method_serial) {
        if (defc) *defc = mcache[h].defc;
        return mcache[h].me;
    }
    VALUE dc = 0;
    rb_me_t *me = lookup_raw(klass, mid, &dc);
    if (me && me->type == ME_UNDEF) me = NULL;
    mcache[h].klass = klass; mcache[h].mid = mid; mcache[h].serial = method_serial; mcache[h].me = me; mcache[h].defc = dc;
    if (defc) *defc = dc;
    return me;
}
/* o método achado depois de defc na cadeia de klass (super) */
rb_me_t *rb13_super_entry(VALUE klass, VALUE defc, ID mid, VALUE *out_defc) {
    VALUE start = 0;
    for (VALUE k = klass; k; k = RCLASS_SUPER_RAW(k)) if (k == defc) { start = RCLASS_SUPER_RAW(k); break; }
    if (!start && defc) start = RCLASS_SUPER_RAW(defc);
    rb_me_t *me = lookup_raw(start, mid, out_defc);
    if (me && me->type == ME_UNDEF) return NULL;
    return me;
}
static VALUE method_owner(VALUE target) {
    return BUILTIN_TYPE(target) == T_ICLASS ? RCLASS_EXT(target)->attached : target;
}
rb_me_t *rb13_add_method(VALUE klass, ID mid, int type, int vis) {
    if (OBJ_FROZEN(klass)) rb_error_frozen_object(klass);
    VALUE target = rb13_method_target(klass);
    rb_me_t *me = calloc(1, sizeof *me);
    me->type = type;
    me->vis = vis;
    me->name = me->orig_name = mid;
    me->owner = method_owner(target);
    me->proc = Qnil;
    me->basic = !vm_ready;
    if (mid == rb13_id_initialize || mid == rb13_id_initialize_copy || mid == rb_intern("initialize_clone") ||
        mid == rb_intern("initialize_dup") || mid == rb13_id_respond_to_missing)
        me->vis = VIS_PRIVATE;
    st_insert(m_tbl_of(target), (st_data_t)mid, (st_data_t)me);
    method_serial++;
    return me;
}
VALUE rb_f_notimplement(int argc, const VALUE *argv, VALUE obj);
void rb13_add_cfunc(VALUE klass, ID mid, VALUE (*func)(), int argc, int vis) {
    if (argc < -2 || argc > 15) rb_raise(rb_eArgError, "arity out of range: %d for -2..15", argc);
    rb_me_t *me = rb13_add_method(klass, mid, (void *)func == (void *)rb_f_notimplement ? ME_NOTIMPL : ME_CFUNC, vis);
    me->func = func;
    me->argc = argc;
}
void rb_define_method_id(VALUE klass, ID mid, VALUE (*func)(), int argc) { rb13_add_cfunc(klass, mid, func, argc, VIS_PUBLIC); }
void rb_define_method(VALUE klass, const char *name, VALUE (*func)(), int argc) { rb13_add_cfunc(klass, rb_intern(name), func, argc, VIS_PUBLIC); }
void rb_define_private_method(VALUE klass, const char *name, VALUE (*func)(), int argc) { rb13_add_cfunc(klass, rb_intern(name), func, argc, VIS_PRIVATE); }
void rb_define_protected_method(VALUE klass, const char *name, VALUE (*func)(), int argc) { rb13_add_cfunc(klass, rb_intern(name), func, argc, VIS_PROTECTED); }
void rb_define_singleton_method(VALUE obj, const char *name, VALUE (*func)(), int argc) {
    rb13_add_cfunc(rb_singleton_class(obj), rb_intern(name), func, argc, VIS_PUBLIC);
}
void rb_define_module_function(VALUE mod, const char *name, VALUE (*func)(), int argc) {
    rb_define_private_method(mod, name, func, argc);
    rb_define_singleton_method(mod, name, func, argc);
}
void rb_define_global_function(const char *name, VALUE (*func)(), int argc) { rb_define_module_function(rb_mKernel, name, func, argc); }
void rb_undef(VALUE klass, ID mid) {
    if (!klass) rb_raise(rb_eTypeError, "no class to undef method");
    if (!rb13_method_entry(klass, mid, NULL))
        rb_name_error(mid, "undefined method `%s' for %s `%s'", rb_id2name(mid),
                      BUILTIN_TYPE(klass) == T_MODULE ? "module" : "class", RSTRING_PTR(rb_class_path(klass)));
    rb13_add_method(klass, mid, ME_UNDEF, VIS_PUBLIC);
}
void rb_undef_method(VALUE klass, const char *name) { rb13_add_method(klass, rb_intern(name), ME_UNDEF, VIS_PUBLIC); }
void rb_remove_method_id(VALUE klass, ID mid) {
    rb13_check_frozen(klass);
    VALUE target = rb13_method_target(klass);
    st_data_t k = (st_data_t)mid, v;
    if (!RCLASS_EXT(target)->m_tbl || !st_lookup(RCLASS_EXT(target)->m_tbl, k, &v) || ((rb_me_t *)v)->type == ME_UNDEF)
        rb_name_error(mid, "method `%s' not defined in %s", rb_id2name(mid), RSTRING_PTR(rb_class_path(klass)));
    st_delete(RCLASS_EXT(target)->m_tbl, &k, NULL);
    method_serial++;
}
void rb_remove_method(VALUE klass, const char *name) { rb_remove_method_id(klass, rb_intern(name)); }
void rb_alias(VALUE klass, ID alias, ID orig) {
    VALUE dc;
    rb_me_t *o = rb13_method_entry(klass, orig, &dc);
    if (!o && BUILTIN_TYPE(klass) == T_MODULE) o = rb13_method_entry(rb_cObject, orig, &dc);
    if (!o)
        rb_name_error(orig, "undefined method `%s' for %s `%s'", rb_id2name(orig),
                      BUILTIN_TYPE(klass) == T_MODULE ? "module" : "class", RSTRING_PTR(rb_class_path(klass)));
    rb_me_t *me = rb13_add_method(klass, alias, o->type, o->vis);
    VALUE keep_owner = me->owner;
    *me = *o;
    me->name = alias;
    me->basic = 0;
    if (o->type != ME_ISEQ && o->type != ME_BMETHOD) me->owner = keep_owner;
}
void rb_define_alias(VALUE klass, const char *a, const char *b) { rb_alias(klass, rb_intern(a), rb_intern(b)); }
void rb_attr(VALUE klass, ID id, int read, int write, int ex) {
    (void)ex;
    const char *n = rb_id2name(id);
    if (!n || (!rb_is_local_id(id) && !rb_is_const_id(id)))
        rb_name_error(id, "invalid attribute name `%s'", n ? n : "?");
    char buf[256];
    snprintf(buf, sizeof buf, "@%s", n);
    ID iv = rb_intern(buf);
    int vis = VIS_PUBLIC;
    if (rb13_th && rb13_th->cfp && ex) {
        rb13_frame_t *f = rb13_th->cfp;
        while (f && (f->flags & FR_CFUNC)) f = f->prev;
        if (f && (f->flags & FR_CLASS) && f->self == klass) vis = f->visi == VIS_MODFUNC ? VIS_PRIVATE : f->visi;
    }
    if (read) { rb_me_t *me = rb13_add_method(klass, id, ME_ATTRR, vis); me->attr = iv; }
    if (write) { rb_me_t *me = rb13_add_method(klass, rb_id_attrset(id), ME_ATTRW, vis); me->attr = iv; }
}
void rb_define_attr(VALUE klass, const char *name, int read, int write) { rb_attr(klass, rb_intern(name), read, write, 0); }
void rb_define_alloc_func(VALUE klass, VALUE (*func)(VALUE)) { ext_of(klass)->allocator = func; }
void rb_undef_alloc_func(VALUE klass) { ext_of(klass)->allocator = NULL; ext_of(klass)->const_priv = (st_table *)1; }
VALUE (*rb_get_alloc_func(VALUE klass))(VALUE) {
    for (VALUE k = klass; k; k = RCLASS_SUPER_RAW(k)) {
        rclass_ext *x = RCLASS_EXT(k);
        if (!x) continue;
        if (x->allocator) return x->allocator;
        if (x->const_priv == (st_table *)1) return NULL;
    }
    return NULL;
}
int rb_method_boundp(VALUE klass, ID id, int ex) {
    rb_me_t *me = rb13_method_entry(klass, id, NULL);
    if (!me || me->type == ME_NOTIMPL) return 0;
    if (ex && me->vis == VIS_PRIVATE) return 0;
    if (ex && me->vis == VIS_PROTECTED) return 0;
    return 1;
}
int rb_method_basic_definition_p(VALUE klass, ID id) {
    rb_me_t *me = rb13_method_entry(klass, id, NULL);
    return me && me->basic;
}
int rb_obj_respond_to_p(VALUE obj, ID id, int priv);

/* ------------------------------------------------------------------ despacho */
static VALUE invoke_cfunc(rb_me_t *me, VALUE recv, int argc, const VALUE *a) {
    VALUE (*f)() = me->func;
    switch (me->argc) {
    case -2: return f(recv, rb_ary_new_from_values(argc, a));
    case -1: return f(argc, a, recv);
    case 0: return f(recv);
    case 1: return f(recv, a[0]);
    case 2: return f(recv, a[0], a[1]);
    case 3: return f(recv, a[0], a[1], a[2]);
    case 4: return f(recv, a[0], a[1], a[2], a[3]);
    case 5: return f(recv, a[0], a[1], a[2], a[3], a[4]);
    case 6: return f(recv, a[0], a[1], a[2], a[3], a[4], a[5]);
    case 7: return f(recv, a[0], a[1], a[2], a[3], a[4], a[5], a[6]);
    case 8: return f(recv, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
    case 9: return f(recv, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8]);
    case 10: return f(recv, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9]);
    case 11: return f(recv, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10]);
    case 12: return f(recv, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10], a[11]);
    case 13: return f(recv, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10], a[11], a[12]);
    case 14: return f(recv, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10], a[11], a[12], a[13]);
    default: return f(recv, a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7], a[8], a[9], a[10], a[11], a[12], a[13], a[14]);
    }
}
void rb13_exec_event_hooks(uint32_t ev, VALUE self, ID mid, VALUE klass, VALUE data);
extern uint32_t rb13_event_mask;
static void stack_check(void) {
    if (ruby_stack_check()) {
        static int dentro;
        if (dentro) return;
        dentro = 1;
        VALUE e = rb_exc_new_cstr(rb_eSysStackError, "stack level too deep");
        dentro = 0;
        rb_exc_raise(e);
    }
}
int ruby_stack_check(void);
VALUE rb13_eval_bmethod(VALUE self, rb_me_t *me, ID mid, VALUE defc, int argc, const VALUE *argv, rb13_block_t *blk);
VALUE rb13_call_me(VALUE recv, ID mid, rb_me_t *me, VALUE defc, int argc, const VALUE *argv, rb13_block_t *blk) {
    switch (me->type) {
    case ME_CFUNC: {
        if (me->argc >= 0 && argc != me->argc) rb_error_arity(argc, me->argc, me->argc);
        stack_check();
        rb13_frame_t f;
        rb13_push_frame(&f, recv, mid, FR_CFUNC);
        f.me = me;
        f.klass = defc;
        f.blk = blk;
        f.argc = argc;
        f.argv = argv;
        if (rb13_event_mask & 0x20) rb13_exec_event_hooks(0x20, recv, mid, me->owner, Qnil);
        VALUE r = invoke_cfunc(me, recv, argc, argv);
        if (rb13_event_mask & 0x40) rb13_exec_event_hooks(0x40, recv, mid, me->owner, r);
        rb13_pop_frame(&f);
        return r;
    }
    case ME_ISEQ:
        stack_check();
        return rb13_call_iseq(recv, me, defc, argc, argv, blk);
    case ME_ATTRR:
        if (argc != 0) rb_error_arity(argc, 0, 0);
        return rb13_ivar_lookup(recv, me->attr, Qnil);
    case ME_ATTRW:
        if (argc != 1) rb_error_arity(argc, 1, 1);
        return rb_ivar_set(recv, me->attr, argv[0]);
    case ME_BMETHOD:
        stack_check();
        return rb13_eval_bmethod(recv, me, mid, defc, argc, argv, blk);
    case ME_NOTIMPL:
        rb_raise(rb_eNotImpError, "%s() function is unimplemented on this machine", rb_id2name(mid));
    default:
        return rb13_nomethod_error(recv, mid, argc, argv, 0);
    }
}
static VALUE call_method_missing(VALUE recv, ID mid, int argc, const VALUE *argv, rb13_block_t *blk, int kind) {
    VALUE dc;
    rb_me_t *mm = rb13_method_entry(rb13_class_of(recv), rb13_id_method_missing, &dc);
    if (mm && !mm->basic) {
        VALUE *a = alloca(sizeof(VALUE) * (size_t)(argc + 1));
        a[0] = rb_id2sym(mid);
        memcpy(a + 1, argv, sizeof(VALUE) * (size_t)argc);
        return rb13_call_me(recv, rb13_id_method_missing, mm, dc, argc + 1, a, blk);
    }
    return rb13_nomethod_error(recv, mid, argc, argv, kind);
}
VALUE rb13_call(VALUE recv, ID mid, int argc, const VALUE *argv, rb13_block_t *blk, int scope) {
    VALUE dc;
    rb_me_t *me = rb13_method_entry(rb13_class_of(recv), mid, &dc);
    if (!me) return call_method_missing(recv, mid, argc, argv, blk, scope == CALL_VCALL ? 3 : 0);
    if (me->vis != VIS_PUBLIC && scope == CALL_PUBLIC) {
        if (me->vis == VIS_PRIVATE) return call_method_missing(recv, mid, argc, argv, blk, 1);
        VALUE self = rb13_cur_self();
        if (!RTEST(rb_obj_is_kind_of(self, rb_class_real(me->owner) ? me->owner : me->owner)))
            return call_method_missing(recv, mid, argc, argv, blk, 2);
    }
    return rb13_call_me(recv, mid, me, dc, argc, argv, blk);
}
static rb13_block_t *take_passed(void) {
    rb13_block_t *b = rb13_th->passed_blk;
    rb13_th->passed_blk = NULL;
    return b;
}
VALUE rb_funcallv(VALUE recv, ID mid, int argc, const VALUE *argv) { return rb13_call(recv, mid, argc, argv, take_passed(), CALL_FCALL); }
VALUE rb_funcallv_public(VALUE recv, ID mid, int argc, const VALUE *argv) { return rb13_call(recv, mid, argc, argv, take_passed(), CALL_PUBLIC); }
VALUE rb_funcall(VALUE recv, ID mid, int n, ...) {
    VALUE *a = alloca(sizeof(VALUE) * (size_t)(n > 0 ? n : 1));
    va_list ap;
    va_start(ap, n);
    for (int i = 0; i < n; i++) a[i] = va_arg(ap, VALUE);
    va_end(ap);
    return rb_funcallv(recv, mid, n, a);
}
VALUE rb_funcall_passing_block(VALUE recv, ID mid, int argc, const VALUE *argv) {
    return rb13_call(recv, mid, argc, argv, rb13_cur_block(), CALL_PUBLIC);
}
VALUE rb_funcall_with_block(VALUE recv, ID mid, int argc, const VALUE *argv, VALUE proc) {
    if (NIL_P(proc)) return rb13_call(recv, mid, argc, argv, NULL, CALL_PUBLIC);
    rb13_block_t b;
    memset(&b, 0, sizeof b);
    b.kind = BLK_PROC;
    b.proc = proc;
    b.lambda = -1;
    return rb13_call(recv, mid, argc, argv, &b, CALL_PUBLIC);
}
VALUE rb_apply(VALUE recv, ID mid, VALUE args) {
    args = rb_ary_to_ary(args);
    VALUE keep = rb_ary_dup(args);
    VALUE r = rb_funcallv(recv, mid, (int)RARRAY_LEN(keep), RARRAY_PTR(keep));
    return r;
}
VALUE rb_eval_cmd(VALUE cmd, VALUE arg, int level) {
    (void)level;
    if (STRING_P(cmd)) return rb_eval_string(RSTRING_PTR(rb13_str_cstr(cmd)));
    arg = rb_ary_to_ary(arg);
    return rb_funcallv(cmd, rb13_id_call, (int)RARRAY_LEN(arg), RARRAY_PTR(arg));
}
VALUE rb_call_super(int argc, const VALUE *argv) {
    rb13_frame_t *f = rb13_th->cfp;
    while (f && !f->me) f = f->prev;
    if (!f) rb_raise(rb_eRuntimeError, "super called outside of method");
    VALUE dc;
    rb_me_t *me = rb13_super_entry(rb13_class_of(f->self), f->klass, f->me->orig_name, &dc);
    if (!me) return call_method_missing(f->self, f->mid, argc, argv, f->blk, 4);
    return rb13_call_me(f->self, f->me->orig_name, me, dc, argc, argv, f->blk);
}
VALUE rb_current_receiver(void) {
    rb13_frame_t *f = rb13_th->cfp;
    if (!f) rb_raise(rb_eRuntimeError, "no self, no life");
    return f->self;
}
ID rb_frame_this_func(void) {
    rb13_frame_t *f = rb13_th->cfp;
    return f && f->me ? f->me->orig_name : (f ? f->mid : 0);
}
ID rb_frame_callee(void) {
    rb13_frame_t *f = rb13_th->cfp;
    return f ? f->mid : 0;
}
int rb_frame_method_id_and_class(ID *idp, VALUE *klassp) {
    rb13_frame_t *f = rb13_th->cfp;
    if (!f || !f->me) return 0;
    if (idp) *idp = f->me->orig_name;
    if (klassp) *klassp = f->me->owner;
    return 1;
}
static VALUE check_funcall_try(VALUE recv, ID mid, int argc, const VALUE *argv, int *found) {
    VALUE dc;
    rb_me_t *me = rb13_method_entry(rb13_class_of(recv), mid, &dc);
    *found = 0;
    if (!me || me->type == ME_NOTIMPL) {
        /* respond_to_missing? decide, e o method_missing atende */
        VALUE dc2;
        rb_me_t *rtm = rb13_method_entry(rb13_class_of(recv), rb13_id_respond_to_missing, &dc2);
        if (rtm && !rtm->basic) {
            VALUE a[2] = {rb_id2sym(mid), Qtrue};
            if (RTEST(rb13_call_me(recv, rb13_id_respond_to_missing, rtm, dc2, 2, a, NULL))) {
                *found = 1;
                return call_method_missing(recv, mid, argc, argv, NULL, 0);
            }
        }
        return Qundef;
    }
    *found = 1;
    return rb13_call_me(recv, mid, me, dc, argc, argv, take_passed());
}
VALUE rb_check_funcall(VALUE recv, ID mid, int argc, const VALUE *argv) {
    int found;
    /* respond_to? redefinido manda, como no Ruby */
    VALUE dc;
    rb_me_t *rt = rb13_method_entry(rb13_class_of(recv), rb13_id_respond_to, &dc);
    if (rt && !rt->basic) {
        VALUE a[2] = {rb_id2sym(mid), Qtrue};
        if (!RTEST(rb13_call_me(recv, rb13_id_respond_to, rt, dc, 2, a, NULL))) return Qundef;
    }
    return check_funcall_try(recv, mid, argc, argv, &found);
}
int rb_obj_respond_to_p(VALUE obj, ID id, int priv) {
    VALUE dc;
    rb_me_t *rt = rb13_method_entry(rb13_class_of(obj), rb13_id_respond_to, &dc);
    if (rt && !rt->basic) {
        VALUE a[2] = {rb_id2sym(id), RB_BOOL(priv)};
        return RTEST(rb13_call_me(obj, rb13_id_respond_to, rt, dc, 2, a, NULL));
    }
    rb_me_t *me = rb13_method_entry(rb13_class_of(obj), id, NULL);
    if (me && me->type != ME_NOTIMPL && (priv || me->vis == VIS_PUBLIC)) return 1;
    if (me && me->type != ME_NOTIMPL) return 0;
    rb_me_t *rtm = rb13_method_entry(rb13_class_of(obj), rb13_id_respond_to_missing, &dc);
    if (rtm && !rtm->basic) {
        VALUE a[2] = {rb_id2sym(id), RB_BOOL(priv)};
        return RTEST(rb13_call_me(obj, rb13_id_respond_to_missing, rtm, dc, 2, a, NULL));
    }
    return 0;
}
VALUE rb_obj_respond_to(VALUE obj, ID id, int priv) { return RB_BOOL(rb_obj_respond_to_p(obj, id, priv)); }
int rb_respond_to(VALUE obj, ID id) { return rb_obj_respond_to_p(obj, id, 0); }

/* ------------------------------------------------------------------ saltos e exceções */
static void error_print(VALUE exc);
void rb13_jump(int state, VALUE val, VALUE target) {
    rb13_tag_t *t = rb13_th->tag;
    if (!t) {
        if (state == TAG_RAISE) {
            error_print(val);
            exit(1);
        }
        if (state == TAG_FATAL) { error_print(val); exit(1); }
        exit(0);
    }
    t->state = state;
    t->val = val;
    t->target = target;
    _longjmp(t->buf, state);
}
void rb_jump_tag(int state) {
    if (state <= 0 || state > TAG_FATAL) rb_raise(rb_eArgError, "unknown tag state %d", state);
    if (state == TAG_RAISE || state == TAG_FATAL) rb13_jump(state, rb13_th->errinfo, Qnil);
    rb13_jump(state, rb13_th->pend_val, rb13_th->pend_target);
}
VALUE rb_errinfo(void) { return rb13_th->errinfo; }
void rb_set_errinfo(VALUE e) {
    if (!NIL_P(e) && !RTEST(rb_obj_is_kind_of(e, rb_eException)))
        rb_raise(rb_eTypeError, "assigning non-exception to $!");
    rb13_th->errinfo = e;
}
VALUE rb13_backtrace_ary(int skip) {
    VALUE a = rb_ary_new();
    for (rb13_frame_t *f = rb13_th->cfp; f; f = f->prev) {
        if (skip > 0) { skip--; continue; }
        if (f->flags & FR_TOP && !f->prev && !f->file) continue;
        const char *file = f->file ? f->file : rb13_cur_file();
        VALUE s;
        if (f->flags & FR_BLOCK) {
            rb13_frame_t *h = f->prev;
            while (h && !h->mid && (h->flags & FR_BLOCK)) h = h->prev;
            const char *n = f->mid ? rb_id2name(f->mid) : NULL;
            s = n ? rb_sprintf("%s:%d:in `block in %s'", file, f->line, n) : rb_sprintf("%s:%d:in `block in <main>'", file, f->line);
        } else if (f->flags & FR_CLASS) {
            s = rb_sprintf("%s:%d:in `<%s:%s>'", file, f->line, BUILTIN_TYPE(f->self) == T_MODULE ? "module" : "class",
                           RSTRING_PTR(rb_class_path(f->self)));
        } else if (f->mid) {
            s = rb_sprintf("%s:%d:in `%s'", file, f->line, rb_id2name(f->mid));
        } else if (f->flags & FR_EVAL) {
            s = rb_sprintf("%s:%d:in `eval'", file, f->line);
        } else {
            s = rb_sprintf("%s:%d:in `<main>'", file, f->line);
        }
        rb_ary_push(a, s);
    }
    return a;
}
VALUE rb_make_backtrace(void) { return rb13_backtrace_ary(0); }
static void setup_exception(VALUE exc) {
    if (SPECIAL_CONST_P(exc)) return;
    if (NIL_P(rb13_ivar_lookup(exc, rb13_id_bt, Qnil))) {
        if (OBJ_FROZEN(exc)) return;
        rb_ivar_set(exc, rb13_id_bt, rb13_backtrace_ary(0));
    }
}
void rb_exc_raise(VALUE exc) {
    if (!RTEST(rb_obj_is_kind_of(exc, rb_eException))) rb_raise(rb_eTypeError, "exception object expected");
    if (exc != rb13_th->errinfo && !NIL_P(rb13_th->errinfo) && !OBJ_FROZEN(exc) &&
        rb13_ivar_lookup(exc, rb13_id_cause, Qundef) == Qundef)
        rb_ivar_set(exc, rb13_id_cause, rb13_th->errinfo);
    setup_exception(exc);
    rb13_th->errinfo = exc;
    if (rb13_event_mask & 0x80) rb13_exec_event_hooks(0x80, rb13_cur_self(), 0, 0, exc);
    rb13_jump(TAG_RAISE, exc, Qnil);
}
void rb_exc_fatal(VALUE exc) {
    setup_exception(exc);
    rb13_th->errinfo = exc;
    rb13_jump(TAG_FATAL, exc, Qnil);
}
void rb_raise(VALUE klass, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    VALUE m = rb_vsprintf(fmt, ap);
    va_end(ap);
    rb_exc_raise(rb_exc_new_str(klass, m));
}
void rb_fatal(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    VALUE m = rb_vsprintf(fmt, ap);
    va_end(ap);
    rb_exc_fatal(rb_exc_new_str(rb_eFatal, m));
}
void rb_bug(const char *fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    char out[1200];
    int n = snprintf(out, sizeof out, "%s:%d: [BUG] %s\nruby 2.6.10 (mOS)\n", rb13_cur_file(), rb13_cur_line(), buf);
    rb13_io_write_fd(2, out, n);
    abort();
}
void rb_bug_errno(const char *msg, int err) { rb_bug("%s: %s (%d)", msg, strerror(err), err); }
VALUE rb_exc_new(VALUE klass, const char *p, long n) { return rb_exc_new_str(klass, rb_str_new(p, n)); }
VALUE rb_exc_new_cstr(VALUE klass, const char *s) { return rb_exc_new_str(klass, rb_str_new_cstr(s)); }
VALUE rb_exc_new_str(VALUE klass, VALUE str) {
    StringValue_noop:;
    VALUE s = str;
    return rb_class_new_instance(1, &s, klass);
}
VALUE rb13_exc_new_fmt(VALUE klass, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    VALUE m = rb_vsprintf(fmt, ap);
    va_end(ap);
    return rb_exc_new_str(klass, m);
}
VALUE rb13_make_exception(int argc, const VALUE *argv) {
    VALUE exc = Qnil;
    switch (argc) {
    case 0: return Qnil;
    case 1:
        if (NIL_P(argv[0])) return Qnil;
        if (STRING_P(argv[0])) return rb_exc_new_str(rb_eRuntimeError, argv[0]);
        /* fallthrough */
    case 2: case 3: {
        exc = rb_check_funcall(argv[0], rb13_id_exception, argc - 1, argv + 1);
        if (exc == Qundef) rb_raise(rb_eTypeError, "exception class/object expected");
        if (!RTEST(rb_obj_is_kind_of(exc, rb_eException))) rb_raise(rb_eTypeError, "exception object expected");
        if (argc == 3) rb_funcall(exc, rb_intern("set_backtrace"), 1, argv[2]);
        return exc;
    }
    default:
        rb_error_arity(argc, 0, 3);
    }
}
VALUE rb_make_exception(int argc, const VALUE *argv) { return rb13_make_exception(argc, argv); }
void rb_error_arity(int argc, int min, int max) {
    if (min == max) rb_raise(rb_eArgError, "wrong number of arguments (given %d, expected %d)", argc, min);
    if (max < 0) rb_raise(rb_eArgError, "wrong number of arguments (given %d, expected %d+)", argc, min);
    rb_raise(rb_eArgError, "wrong number of arguments (given %d, expected %d..%d)", argc, min, max);
}
void rb_name_error(ID id, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    VALUE m = rb_vsprintf(fmt, ap);
    va_end(ap);
    VALUE a[2] = {m, rb_id2sym(id)};
    rb_exc_raise(rb_class_new_instance(2, a, rb_eNameError));
}
void rb_name_error_str(VALUE str, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    VALUE m = rb_vsprintf(fmt, ap);
    va_end(ap);
    VALUE a[2] = {m, str};
    rb_exc_raise(rb_class_new_instance(2, a, rb_eNameError));
}
VALUE rb13_nomethod_error(VALUE recv, ID mid, int argc, const VALUE *argv, int kind) {
    const char *what = kind == 1 ? "private method" : kind == 2 ? "protected method" : kind == 4 ? "super: no superclass method" : "method";
    VALUE desc;
    if (NIL_P(recv)) desc = rb_str_new_cstr("nil:NilClass");
    else if (recv == Qtrue) desc = rb_str_new_cstr("true:TrueClass");
    else if (recv == Qfalse) desc = rb_str_new_cstr("false:FalseClass");
    else if (!SPECIAL_CONST_P(recv) && (BUILTIN_TYPE(recv) == T_CLASS || BUILTIN_TYPE(recv) == T_MODULE))
        desc = rb_sprintf("%s:%s", RSTRING_PTR(rb_class_path(recv)), BUILTIN_TYPE(recv) == T_CLASS ? "Class" : "Module");
    else if (recv == rb13_top_self) desc = rb_str_new_cstr("main:Object");
    else desc = rb_sprintf("%s", rb_obj_classname(recv));
    VALUE m;
    if (kind == 4) m = rb_sprintf("super: no superclass method `%s' for %s", rb_id2name(mid), RSTRING_PTR(desc));
    else if (kind == 3) m = rb_sprintf("undefined local variable or method `%s' for %s", rb_id2name(mid), RSTRING_PTR(desc));
    else m = rb_sprintf("undefined %s `%s' for %s", what, rb_id2name(mid), RSTRING_PTR(desc));
    VALUE exc;
    if (kind == 3) {
        VALUE a[2] = {m, rb_id2sym(mid)};
        exc = rb_class_new_instance(2, a, rb_eNameError);
    } else {
        VALUE a[3] = {m, rb_id2sym(mid), rb_ary_new_from_values(argc, argv)};
        exc = rb_class_new_instance(3, a, rb_eNoMethodError);
    }
    rb_ivar_set(exc, rb13_id_receiver, recv);
    rb_exc_raise(exc);
}
void rb_error_frozen(const char *what) { rb_raise(rb_eFrozenError, "can't modify frozen %s", what); }
void rb_error_frozen_object(VALUE obj) {
    VALUE e = rb13_exc_new_fmt(rb_eFrozenError, "can't modify frozen %s", rb_obj_classname(obj));
    rb_ivar_set(e, rb13_id_receiver, obj);
    rb_exc_raise(e);
}
void rb_check_frozen(VALUE obj) { rb13_check_frozen(obj); }
void rb_check_copyable(VALUE obj, VALUE orig) {
    (void)orig;
    rb13_check_frozen(obj);
}
void rb_notimplement(void) {
    rb_raise(rb_eNotImpError, "%s() function is unimplemented on this machine", rb_id2name(rb_frame_this_func()));
}
VALUE rb_f_notimplement(int argc, const VALUE *argv, VALUE obj) {
    (void)argc; (void)argv; (void)obj;
    rb_notimplement();
}
void rb_interrupt(void) { rb_exc_raise(rb_exc_new_cstr(rb_eInterrupt, "")); }
void rb_exit(int status) {
    VALUE a[2] = {INT2FIX(status), rb_str_new_cstr("exit")};
    rb_exc_raise(rb_class_new_instance(2, a, rb_eSystemExit));
}
void rb_iter_break_value(VALUE v) {
    rb13_frame_t *f = rb13_th->cfp;
    while (f && !f->cur_blk) f = f->prev;
    if (!f || NIL_P(f->cur_blk->break_tag) || !f->cur_blk->break_tag) rb_raise(rb_eLocalJumpError, "break from proc-closure");
    rb13_jump(TAG_BREAK, v, f->cur_blk->break_tag);
}
void rb_iter_break(void) { rb_iter_break_value(Qnil); }

/* impressão do erro no topo */
static void error_print(VALUE exc) {
    if (NIL_P(exc) || SPECIAL_CONST_P(exc)) return;
    if (RTEST(rb_obj_is_kind_of(exc, rb_eSystemExit))) return;
    int st;
    extern VALUE rb13_exc_full_message(VALUE exc);
    VALUE s = rb_protect(rb13_exc_full_message, exc, &st);
    if (st || !STRING_P(s)) {
        const char *m = "unhandled exception\n";
        rb13_io_write_fd(2, m, (long)strlen(m));
        return;
    }
    rb13_io_write_fd(2, RSTRING_PTR(s), RSTRING_LEN(s));
}
void rb13_error_print(VALUE exc) { error_print(exc); }
void rb_backtrace(void) {
    VALUE bt = rb13_backtrace_ary(0);
    for (long i = 0; i < RARRAY_LEN(bt); i++) {
        VALUE l = RARRAY_AREF(bt, i);
        rb13_io_write_fd(2, "\tfrom ", 6);
        rb13_io_write_fd(2, RSTRING_PTR(l), RSTRING_LEN(l));
        rb13_io_write_fd(2, "\n", 1);
    }
}

/* proteção */
VALUE rb_protect(VALUE (*func)(VALUE), VALUE arg, int *state) {
    rb13_tag_t tag;
    volatile VALUE result = Qnil;
    RB13_PUSH_TAG(tag);
    int st = RB13_EXEC_TAG(tag);
    if (st == 0) result = func(arg);
    RB13_POP_TAG(tag);
    if (st) {
        result = Qnil;
        if (st != TAG_RAISE && st != TAG_FATAL) { rb13_th->pend_val = tag.val; rb13_th->pend_target = tag.target; }
    }
    if (state) *state = st;
    return result;
}
VALUE rb_ensure(VALUE (*b)(VALUE), VALUE d1, VALUE (*e)(VALUE), VALUE d2) {
    rb13_tag_t tag;
    volatile VALUE result = Qnil;
    RB13_PUSH_TAG(tag);
    int st = RB13_EXEC_TAG(tag);
    if (st == 0) result = b(d1);
    RB13_POP_TAG(tag);
    VALUE errinfo = rb13_th->errinfo;
    e(d2);
    if (st) {
        if (st == TAG_RAISE) rb13_th->errinfo = errinfo;
        rb13_jump(st, tag.val, tag.target);
    }
    return result;
}
static VALUE rescue_impl(VALUE (*b)(VALUE), VALUE d1, VALUE (*r)(VALUE, VALUE), VALUE d2, const VALUE *classes, int nc) {
    rb13_tag_t tag;
    volatile VALUE result = Qnil;
    VALUE old_err = rb13_th->errinfo;
    RB13_PUSH_TAG(tag);
    int st = RB13_EXEC_TAG(tag);
    if (st == 0) result = b(d1);
    RB13_POP_TAG(tag);
    if (st == TAG_RAISE) {
        VALUE exc = rb13_th->errinfo;
        int ok = 0;
        for (int i = 0; i < nc && !ok; i++) if (RTEST(rb_obj_is_kind_of(exc, classes[i]))) ok = 1;
        if (!ok) rb13_jump(st, tag.val, tag.target);
        if (r) result = r(d2, exc);
        else result = Qnil;
        rb13_th->errinfo = old_err;
        return result;
    }
    if (st) rb13_jump(st, tag.val, tag.target);
    return result;
}
VALUE rb_rescue2(VALUE (*b)(VALUE), VALUE d1, VALUE (*r)(VALUE, VALUE), VALUE d2, ...) {
    VALUE cls[32];
    int nc = 0;
    va_list ap;
    va_start(ap, d2);
    for (VALUE c; nc < 32 && (c = va_arg(ap, VALUE)) != 0;) cls[nc++] = c;
    va_end(ap);
    return rescue_impl(b, d1, r, d2, cls, nc);
}
VALUE rb_rescue(VALUE (*b)(VALUE), VALUE d1, VALUE (*r)(VALUE, VALUE), VALUE d2) {
    VALUE c = rb_eStandardError;
    return rescue_impl(b, d1, r, d2, &c, 1);
}

/* catch/throw */
typedef struct catchent { VALUE tag; struct catchent *prev; rb13_thread_t *th; } catchent;
static catchent *catches;
VALUE rb13_eUncaughtThrow;
VALUE rb_catch_obj(VALUE t, rb_block_call_func *func, VALUE data) {
    catchent ce = {t, catches, rb13_th};
    catches = &ce;
    rb13_tag_t tag;
    volatile VALUE result = Qnil;
    RB13_PUSH_TAG(tag);
    int st = RB13_EXEC_TAG(tag);
    if (st == 0) result = func(t, data, 1, &t, Qnil);
    RB13_POP_TAG(tag);
    catches = ce.prev;
    if (st == TAG_THROW && tag.target == t) return tag.val;
    if (st) rb13_jump(st, tag.val, tag.target);
    return result;
}
VALUE rb_catch(const char *name, rb_block_call_func *func, VALUE data) { return rb_catch_obj(rb_id2sym(rb_intern(name)), func, data); }
void rb_throw_obj(VALUE t, VALUE val) {
    for (catchent *c = catches; c; c = c->prev)
        if (c->th == rb13_th && (c->tag == t || (STRING_P(t) && STRING_P(c->tag) && rb13_obj_equal(t, c->tag) && 0)))
            rb13_jump(TAG_THROW, val, c->tag);
    VALUE a[3] = {rb_sprintf("uncaught throw %s", RSTRING_PTR(rb_inspect(t))), t, val};
    VALUE e = rb_class_new_instance(1, a, rb13_eUncaughtThrow);
    rb_ivar_set(e, rb_intern("tag"), t);
    rb_ivar_set(e, rb_intern("value"), val);
    rb_exc_raise(e);
}
void rb_throw(const char *name, VALUE val) { rb_throw_obj(rb_id2sym(rb_intern(name)), val); }
int rb13_catch_active(VALUE t) {
    for (catchent *c = catches; c; c = c->prev) if (c->th == rb13_th && c->tag == t) return 1;
    return 0;
}

/* ------------------------------------------------------------------ blocos e Proc */
VALUE rb_cProc;
typedef struct { rb13_block_t blk; int lambda; int from_method; VALUE outer_proc; VALUE method; } rb13_proc_t;
static void proc_mark(void *p) {
    rb13_proc_t *x = p;
    rb_gc_mark(x->blk.self); rb_gc_mark(x->blk.env); rb_gc_mark(x->blk.cref); rb_gc_mark(x->blk.data);
    rb_gc_mark(x->blk.proc); rb_gc_mark(x->blk.klass); rb_gc_mark(x->blk.home_tag); rb_gc_mark(x->outer_proc);
    rb_gc_mark(x->method); rb_gc_mark(x->blk.break_tag);
}
static size_t proc_size(const void *p) { (void)p; return sizeof(rb13_proc_t); }
const rb_data_type_t rb13_proc_type = {"proc", {proc_mark, RUBY_DEFAULT_FREE, proc_size, {0, 0}}, NULL, NULL, 0};
VALUE rb_obj_is_proc(VALUE v) { return RB_BOOL(rb_typeddata_is_kind_of(v, &rb13_proc_type)); }
rb13_block_t *rb13_proc_block(VALUE proc) { return &((rb13_proc_t *)rb_check_typeddata(proc, &rb13_proc_type))->blk; }
int rb13_proc_lambda(VALUE proc) { return ((rb13_proc_t *)rb_check_typeddata(proc, &rb13_proc_type))->lambda; }
VALUE rb13_proc_new_from_block(rb13_block_t *b, int lambda) {
    if (!b) rb_raise(rb_eArgError, "tried to create Proc object without a block");
    if (b->kind == BLK_PROC) return b->proc;
    rb13_proc_t *p = ruby_xcalloc(1, sizeof *p);
    p->blk = *b;
    p->lambda = lambda;
    p->blk.lambda = lambda;
    p->outer_proc = Qnil;
    p->method = Qnil;
    VALUE obj = rb_data_typed_object_wrap(rb_cProc, p, &rb13_proc_type);
    if (b->outer_blk) {
        p->outer_proc = rb13_proc_new_from_block(b->outer_blk, b->outer_blk->kind == BLK_PROC ? -1 : 0);
        p->blk.outer_blk = rb13_proc_block(p->outer_proc);
    }
    return obj;
}
void rb13_proc_set_method(VALUE proc, VALUE m) { ((rb13_proc_t *)rb_check_typeddata(proc, &rb13_proc_type))->method = m; }
VALUE rb13_proc_method(VALUE proc) { return ((rb13_proc_t *)rb_check_typeddata(proc, &rb13_proc_type))->method; }
rb13_block_t *rb13_cur_block(void) {
    rb13_frame_t *f = rb13_th->cfp;
    return f ? f->blk : NULL;
}
int rb_block_given_p(void) { return rb13_cur_block() != NULL; }
void rb_need_block(void) {
    if (!rb_block_given_p()) rb_raise(rb_eLocalJumpError, "no block given");
}
VALUE rb_block_proc(void) {
    rb13_block_t *b = rb13_cur_block();
    if (!b) rb_raise(rb_eArgError, "tried to create Proc object without a block");
    return rb13_proc_new_from_block(b, b->kind == BLK_PROC ? rb13_proc_lambda(b->proc) : 0);
}
VALUE rb_block_lambda(void) {
    rb13_block_t *b = rb13_cur_block();
    if (!b) rb_raise(rb_eArgError, "tried to create Proc object without a block");
    if (b->kind == BLK_PROC) return b->proc;
    return rb13_proc_new_from_block(b, 1);
}
VALUE rb13_eval_yield(rb13_block_t *b, int argc, const VALUE *argv, VALUE blockarg, VALUE self, int use_self, int lambda);
VALUE rb13_yield_blk(rb13_block_t *b, int argc, const VALUE *argv, VALUE blockarg, VALUE self_override, int use_self) {
    if (!b) rb_raise(rb_eLocalJumpError, "no block given (yield)");
    switch (b->kind) {
    case BLK_NODE:
        return rb13_eval_yield(b, argc, argv, blockarg, self_override, use_self, b->lambda > 0);
    case BLK_IFUNC: {
        rb13_frame_t f;
        rb13_push_frame(&f, rb13_cur_self(), rb13_th->cfp ? rb13_th->cfp->mid : 0, FR_BLOCK | FR_CFUNC);
        f.cur_blk = b;
        f.blk = b->outer_blk;
        VALUE arg = b->lambda > 0 ? rb_ary_new_from_values(argc, argv) : argc > 0 ? argv[0] : Qnil;
        VALUE r = b->func(arg, b->data, argc, argv, blockarg);
        rb13_pop_frame(&f);
        return r;
    }
    case BLK_PROC: {
        rb13_block_t *pb = rb13_proc_block(b->proc);
        rb13_block_t *blk = NULL, tmp;
        if (!NIL_P(blockarg) && blockarg) {
            memset(&tmp, 0, sizeof tmp);
            tmp.kind = BLK_PROC;
            tmp.proc = blockarg;
            blk = &tmp;
        }
        if (pb->kind == BLK_NODE)
            return rb13_eval_yield(pb, argc, argv, blockarg, self_override, use_self, rb13_proc_lambda(b->proc) > 0);
        return rb13_proc_call_args(b->proc, argc, argv, blk);
    }
    case BLK_SYM: {
        if (argc < 1) rb_raise(rb_eArgError, "no receiver given");
        rb13_block_t *blk = NULL, tmp;
        if (!NIL_P(blockarg) && blockarg) {
            memset(&tmp, 0, sizeof tmp);
            tmp.kind = BLK_PROC;
            tmp.proc = blockarg;
            blk = &tmp;
        }
        return rb13_call(argv[0], b->sym, argc - 1, argv + 1, blk, CALL_PUBLIC);
    }
    }
    return Qnil;
}
VALUE rb13_proc_call_args(VALUE proc, int argc, const VALUE *argv, rb13_block_t *blk) {
    rb13_proc_t *p = rb_check_typeddata(proc, &rb13_proc_type);
    VALUE ba = Qnil;
    if (blk) ba = rb13_proc_new_from_block(blk, blk->kind == BLK_PROC ? -1 : 0);
    if (p->blk.kind == BLK_NODE) return rb13_eval_yield(&p->blk, argc, argv, ba, Qnil, 0, p->lambda > 0);
    rb13_block_t b = p->blk;
    b.lambda = p->lambda;
    return rb13_yield_blk(&b, argc, argv, ba, Qnil, 0);
}
VALUE rb_proc_call(VALUE proc, VALUE args) {
    args = rb_ary_to_ary(args);
    return rb13_proc_call_args(proc, (int)RARRAY_LEN(args), RARRAY_PTR(args), NULL);
}
VALUE rb_proc_call_with_block(VALUE proc, int argc, const VALUE *argv, VALUE passed) {
    rb13_block_t b, *bp = NULL;
    if (!NIL_P(passed)) { memset(&b, 0, sizeof b); b.kind = BLK_PROC; b.proc = passed; bp = &b; }
    return rb13_proc_call_args(proc, argc, argv, bp);
}
VALUE rb_proc_lambda_p(VALUE proc) { return RB_BOOL(rb13_proc_lambda(proc) > 0); }
int rb_proc_arity(VALUE proc) {
    rb13_proc_t *p = rb_check_typeddata(proc, &rb13_proc_type);
    if (p->blk.kind == BLK_NODE) {
        int req, opt, rest, post, kw;
        long a = rb13_node_arity(p->blk.node, &req, &opt, &rest, &post, &kw);
        if (p->lambda <= 0 && (opt || rest)) return -(req + post) - 1;
        return (int)a;
    }
    if (p->blk.kind == BLK_SYM) return -2;
    if (p->blk.kind == BLK_PROC) return rb_proc_arity(p->blk.proc);
    return p->lambda > 0 ? -1 : -1;
}
VALUE rb_proc_new(rb_block_call_func *func, VALUE val) {
    rb13_block_t b;
    memset(&b, 0, sizeof b);
    b.kind = BLK_IFUNC;
    b.func = func;
    b.data = val;
    b.self = rb13_cur_self();
    b.break_tag = Qnil;
    return rb13_proc_new_from_block(&b, 0);
}
VALUE rb13_sym_to_proc(ID mid) {
    rb13_block_t b;
    memset(&b, 0, sizeof b);
    b.kind = BLK_SYM;
    b.sym = mid;
    b.break_tag = Qnil;
    return rb13_proc_new_from_block(&b, 1);
}
VALUE rb_yield_values2(int argc, const VALUE *argv) {
    return rb13_yield_blk(rb13_cur_block(), argc, argv, Qnil, Qnil, 0);
}
VALUE rb_yield(VALUE v) {
    if (v == Qundef) return rb_yield_values2(0, NULL);
    return rb_yield_values2(1, &v);
}
VALUE rb_yield_values(int n, ...) {
    VALUE *a = alloca(sizeof(VALUE) * (size_t)(n > 0 ? n : 1));
    va_list ap;
    va_start(ap, n);
    for (int i = 0; i < n; i++) a[i] = va_arg(ap, VALUE);
    va_end(ap);
    return rb_yield_values2(n, a);
}
VALUE rb_yield_splat(VALUE ary) {
    VALUE a = rb_check_array_type(ary);
    if (NIL_P(a)) rb_raise(rb_eArgError, "not an array");
    VALUE keep = rb_ary_dup(a);
    return rb_yield_values2((int)RARRAY_LEN(keep), RARRAY_PTR(keep));
}
VALUE rb_yield_block(VALUE yielded, VALUE cbarg, int argc, const VALUE *argv, VALUE blockarg) {
    (void)yielded; (void)cbarg;
    return rb13_yield_blk(rb13_cur_block(), argc, argv, blockarg, Qnil, 0);
}
static void init_ifunc(rb13_block_t *b, rb_block_call_func *func, VALUE data) {
    memset(b, 0, sizeof *b);
    b->kind = BLK_IFUNC;
    b->func = func;
    b->data = data;
    b->self = rb13_cur_self();
    b->outer_blk = rb13_cur_block();
    b->break_tag = rb13_new_tag_id();
}
VALUE rb13_call_with_ifunc(VALUE obj, ID mid, int argc, const VALUE *argv, rb_block_call_func *func, VALUE data) {
    if (!func) return rb13_call(obj, mid, argc, argv, NULL, CALL_FCALL);
    rb13_block_t b;
    init_ifunc(&b, func, data);
    rb13_tag_t tag;
    volatile VALUE result = Qnil;
    RB13_PUSH_TAG(tag);
    int st = RB13_EXEC_TAG(tag);
    if (st == 0) result = rb13_call(obj, mid, argc, argv, &b, CALL_FCALL);
    RB13_POP_TAG(tag);
    if (st == TAG_BREAK && tag.target == b.break_tag) return tag.val;
    if (st) rb13_jump(st, tag.val, tag.target);
    return result;
}
VALUE rb_block_call(VALUE obj, ID mid, int argc, const VALUE *argv, rb_block_call_func *func, VALUE data2) {
    return rb13_call_with_ifunc(obj, mid, argc, argv, func, data2);
}
VALUE rb_iterate(VALUE (*it_proc)(VALUE), VALUE data1, rb_block_call_func *bl_proc, VALUE data2) {
    rb13_block_t b;
    init_ifunc(&b, bl_proc, data2);
    rb13_tag_t tag;
    volatile VALUE result = Qnil;
    RB13_PUSH_TAG(tag);
    int st = RB13_EXEC_TAG(tag);
    if (st == 0) {
        rb13_th->passed_blk = &b;
        result = it_proc(data1);
    }
    rb13_th->passed_blk = NULL;
    RB13_POP_TAG(tag);
    if (st == TAG_BREAK && tag.target == b.break_tag) return tag.val;
    if (st) rb13_jump(st, tag.val, tag.target);
    return result;
}
VALUE rb_each(VALUE obj) { return rb_funcallv(obj, rb13_id_each, 0, NULL); }

/* ------------------------------------------------------------------ variáveis de instância */
static st_table *genivs;
void rb13_free_generic_ivar(VALUE obj) {
    st_data_t k = (st_data_t)obj, v;
    if (genivs && st_delete(genivs, &k, &v)) st_free_table((st_table *)v);
}
void rb_free_generic_ivar(VALUE obj) { rb13_free_generic_ivar(obj); }
void rb13_mark_generic_ivar(VALUE obj) {
    st_data_t v;
    if (genivs && st_lookup(genivs, (st_data_t)obj, &v)) rb_mark_tbl((st_table *)v);
}
static st_table *gen_tbl(VALUE obj, int create) {
    st_data_t v;
    if (genivs && st_lookup(genivs, (st_data_t)obj, &v)) return (st_table *)v;
    if (!create) return NULL;
    if (!genivs) genivs = st_init_numtable();
    st_table *t = st_init_numtable();
    st_insert(genivs, (st_data_t)obj, (st_data_t)t);
    RBASIC(obj)->flags |= FL_EXIVAR;
    return t;
}
static st_table *iv_index_of(VALUE obj, int create) {
    VALUE k = rb_class_real(RBASIC(obj)->klass);
    if (!k) return NULL;
    rclass_ext *x = ext_of(k);
    if (!x->iv_index_tbl && create) x->iv_index_tbl = st_init_numtable();
    return x->iv_index_tbl;
}
VALUE rb13_ivar_lookup(VALUE obj, ID id, VALUE undef) {
    if (SPECIAL_CONST_P(obj)) return undef;
    st_data_t v;
    switch (BUILTIN_TYPE(obj)) {
    case T_OBJECT: {
        st_table *ix = RBASIC(obj)->klass ? iv_index_of(obj, 0) : NULL;
        if (!ix) break;
        if (!st_lookup(ix, (st_data_t)id, &v)) return undef;
        if (v >= ROBJECT(obj)->as.heap.numiv) return undef;
        VALUE r = ROBJECT(obj)->as.heap.ivptr[v];
        return r == Qundef ? undef : r;
    }
    case T_CLASS: case T_MODULE:
        if (RCLASS_EXT(obj)->iv_tbl && st_lookup(RCLASS_EXT(obj)->iv_tbl, (st_data_t)id, &v)) return (VALUE)v;
        return undef;
    default: break;
    }
    st_table *t = gen_tbl(obj, 0);
    if (t && st_lookup(t, (st_data_t)id, &v)) return (VALUE)v;
    return undef;
}
VALUE rb_ivar_get(VALUE obj, ID id) {
    VALUE v = rb13_ivar_lookup(obj, id, Qundef);
    if (v == Qundef) {
        if (RTEST(*(VALUE *)rb_ruby_verbose_ptr()) && rb_is_instance_id(id))
            rb_warning("instance variable %s not initialized", rb_id2name(id));
        return Qnil;
    }
    return v;
}
VALUE *rb_ruby_verbose_ptr(void);
VALUE rb_attr_get(VALUE obj, ID id) { return rb13_ivar_lookup(obj, id, Qnil); }
VALUE rb_ivar_set(VALUE obj, ID id, VALUE val) {
    if (SPECIAL_CONST_P(obj)) {
        if (OBJ_FROZEN(obj)) rb_error_frozen_object(obj);
    }
    rb13_check_frozen(obj);
    switch (BUILTIN_TYPE(obj)) {
    case T_OBJECT:
        if (RBASIC(obj)->klass) {
            st_table *ix = iv_index_of(obj, 1);
            st_data_t idx;
            if (!st_lookup(ix, (st_data_t)id, &idx)) { idx = ix->num_entries; st_insert(ix, (st_data_t)id, idx); }
            struct RObject *o = ROBJECT(obj);
            if (idx >= o->as.heap.numiv) {
                uint32_t n = (uint32_t)idx + 1;
                if (n < 4) n = 4;
                if (n < o->as.heap.numiv * 2) n = o->as.heap.numiv * 2;
                o->as.heap.ivptr = realloc(o->as.heap.ivptr, sizeof(VALUE) * n);
                for (uint32_t i = o->as.heap.numiv; i < n; i++) o->as.heap.ivptr[i] = Qundef;
                o->as.heap.numiv = n;
                o->as.heap.iv_index_tbl = ix;
            }
            o->as.heap.ivptr[idx] = val;
            return val;
        }
        break;
    case T_CLASS: case T_MODULE: {
        rclass_ext *x = ext_of(obj);
        if (!x->iv_tbl) x->iv_tbl = st_init_numtable();
        st_insert(x->iv_tbl, (st_data_t)id, (st_data_t)val);
        return val;
    }
    default: break;
    }
    st_insert(gen_tbl(obj, 1), (st_data_t)id, (st_data_t)val);
    return val;
}
VALUE rb_ivar_defined(VALUE obj, ID id) { return RB_BOOL(rb13_ivar_lookup(obj, id, Qundef) != Qundef); }
VALUE rb_iv_get(VALUE obj, const char *name) { return rb_ivar_get(obj, rb_intern(name)); }
VALUE rb_iv_set(VALUE obj, const char *name, VALUE v) { return rb_ivar_set(obj, rb_intern(name), v); }
typedef int ivar_fn(ID, VALUE, st_data_t);
void rb_ivar_foreach(VALUE obj, int (*func)(), st_data_t arg) {
    ivar_fn *fn = (ivar_fn *)func;
    if (SPECIAL_CONST_P(obj)) return;
    st_data_t k, v;
    st_index_t i = 0;
    if (BUILTIN_TYPE(obj) == T_OBJECT && RBASIC(obj)->klass) {
        st_table *ix = iv_index_of(obj, 0);
        if (!ix) return;
        while (rb13_st_next(ix, &i, &k, &v)) {
            if (v >= ROBJECT(obj)->as.heap.numiv) continue;
            VALUE val = ROBJECT(obj)->as.heap.ivptr[v];
            if (val == Qundef) continue;
            if (fn((ID)k, val, arg) == ST_STOP) return;
        }
        return;
    }
    st_table *t = (BUILTIN_TYPE(obj) == T_CLASS || BUILTIN_TYPE(obj) == T_MODULE) ? RCLASS_EXT(obj)->iv_tbl : gen_tbl(obj, 0);
    if (!t) return;
    while (rb13_st_next(t, &i, &k, &v))
        if (fn((ID)k, (VALUE)v, arg) == ST_STOP) return;
}
static int count_i(ID id, VALUE v, st_data_t a) {
    (void)v;
    if (rb_is_instance_id(id)) (*(long *)a)++;
    return ST_CONTINUE;
}
size_t rb_ivar_count(VALUE obj) {
    long n = 0;
    rb_ivar_foreach(obj, (int (*)())count_i, (st_data_t)&n);
    return (size_t)n;
}
static int ivs_i(ID id, VALUE v, st_data_t a) {
    (void)v;
    if (rb_is_instance_id(id)) rb_ary_push((VALUE)a, rb_id2sym(id));
    return ST_CONTINUE;
}
VALUE rb_obj_instance_variables(VALUE obj) {
    VALUE a = rb_ary_new();
    rb_ivar_foreach(obj, (int (*)())ivs_i, (st_data_t)a);
    return a;
}
VALUE rb_obj_remove_instance_variable(VALUE obj, VALUE name) {
    ID id = rb_check_id(&name);
    rb13_check_frozen(obj);
    if (!id || !rb_is_instance_id(id)) {
        if (id && !rb_is_instance_id(id)) rb_name_error(id, "`%s' is not allowed as an instance variable name", rb_id2name(id));
        rb_name_error_str(name, "instance variable %s not defined", RSTRING_PTR(rb_obj_as_string(name)));
    }
    VALUE v = rb13_ivar_lookup(obj, id, Qundef);
    if (v == Qundef) rb_name_error(id, "instance variable %s not defined", rb_id2name(id));
    if (BUILTIN_TYPE(obj) == T_OBJECT && RBASIC(obj)->klass) {
        st_data_t idx;
        if (st_lookup(iv_index_of(obj, 0), (st_data_t)id, &idx)) ROBJECT(obj)->as.heap.ivptr[idx] = Qundef;
    } else {
        st_table *t = (BUILTIN_TYPE(obj) == T_CLASS || BUILTIN_TYPE(obj) == T_MODULE) ? RCLASS_EXT(obj)->iv_tbl : gen_tbl(obj, 0);
        st_data_t k = (st_data_t)id;
        if (t) st_delete(t, &k, NULL);
    }
    return v;
}
static int copy_iv_i(ID id, VALUE v, st_data_t a) { rb_ivar_set((VALUE)a, id, v); return ST_CONTINUE; }
void rb_copy_generic_ivar(VALUE clone, VALUE obj) {
    st_table *t = gen_tbl(obj, 0);
    if (!t) return;
    st_data_t k, v;
    st_index_t i = 0;
    st_table *n = gen_tbl(clone, 1);
    while (rb13_st_next(t, &i, &k, &v)) st_insert(n, k, v);
}
void rb13_copy_ivars(VALUE dst, VALUE src) {
    int f = OBJ_FROZEN(dst) ? 1 : 0;
    if (f) RBASIC(dst)->flags &= ~FL_FREEZE;
    rb_ivar_foreach(src, (int (*)())copy_iv_i, (st_data_t)dst);
    if (f) RBASIC(dst)->flags |= FL_FREEZE;
}

/* ------------------------------------------------------------------ constantes */
static st_table *autoloads;   /* (mod ^ id) -> [mod, id, path] */
#define AUTOLOAD_MARK Qundef
static st_index_t al_key(VALUE mod, ID id) { return (st_index_t)(mod * 31 + id); }
void rb_autoload(VALUE mod, ID id, const char *file) {
    if (!file || !*file) rb_raise(rb_eArgError, "empty file name");
    int found;
    VALUE cur = rb13_const_lookup(mod, id, 0, 0, &found);
    if (found && cur != AUTOLOAD_MARK) return;
    if (!autoloads) autoloads = st_init_numtable();
    VALUE ent = rb_ary_new_from_args(3, mod, rb_id2sym(id), rb_str_freeze(rb_str_new_cstr(file)));
    rb_gc_register_mark_object(ent);
    st_insert(autoloads, al_key(mod, id), (st_data_t)ent);
    rclass_ext *x = ext_of(mod);
    if (!x->const_tbl) x->const_tbl = st_init_numtable();
    st_insert(x->const_tbl, (st_data_t)id, (st_data_t)AUTOLOAD_MARK);
}
VALUE rb_autoload_p(VALUE mod, ID id) {
    st_data_t v;
    for (VALUE k = mod; k; k = RCLASS_SUPER_RAW(k)) {
        VALUE real = BUILTIN_TYPE(k) == T_ICLASS ? RCLASS_EXT(k)->attached : k;
        if (autoloads && st_lookup(autoloads, al_key(real, id), &v)) {
            rclass_ext *x = RCLASS_EXT(real);
            st_data_t cv;
            if (x->const_tbl && st_lookup(x->const_tbl, (st_data_t)id, &cv) && cv == AUTOLOAD_MARK) return RARRAY_AREF((VALUE)v, 2);
        }
    }
    return Qnil;
}
VALUE rb_f_require(VALUE self, VALUE fname);
VALUE rb_autoload_load(VALUE mod, ID id) {
    st_data_t v;
    if (!autoloads || !st_lookup(autoloads, al_key(mod, id), &v)) return Qfalse;
    VALUE path = RARRAY_AREF((VALUE)v, 2);
    st_data_t k = al_key(mod, id);
    st_delete(autoloads, &k, NULL);
    rclass_ext *x = RCLASS_EXT(mod);
    st_data_t cv, kk = (st_data_t)id;
    if (x->const_tbl && st_lookup(x->const_tbl, kk, &cv) && cv == AUTOLOAD_MARK) st_delete(x->const_tbl, &kk, NULL);
    rb_f_require(rb13_top_self, path);
    return Qtrue;
}
VALUE rb13_const_lookup(VALUE mod, ID id, int recurse, int exclude_object, int *found) {
    *found = 0;
    for (VALUE k = mod; k; k = recurse ? RCLASS_SUPER_RAW(k) : 0) {
        if (exclude_object && k == rb_cObject && mod != rb_cObject) break;
        rclass_ext *x = RCLASS_EXT(k);
        st_data_t v;
        if (x && x->const_tbl && st_lookup(x->const_tbl, (st_data_t)id, &v)) {
            VALUE real = BUILTIN_TYPE(k) == T_ICLASS ? x->attached : k;
            if ((VALUE)v == AUTOLOAD_MARK) {
                if (rb_autoload_load(real, id) == Qtrue) return rb13_const_lookup(mod, id, recurse, exclude_object, found);
                continue;
            }
            *found = 1;
            return (VALUE)v;
        }
        if (!recurse) break;
    }
    return Qundef;
}
VALUE rb_mod_const_missing(VALUE mod, VALUE name) {
    ID id = rb_sym2id(name);
    if (mod == rb_cObject || !mod) rb_name_error(id, "uninitialized constant %s", rb_id2name(id));
    rb_name_error(id, "uninitialized constant %s::%s", RSTRING_PTR(rb_class_path(mod)), rb_id2name(id));
}
static VALUE const_missing(VALUE mod, ID id) { return rb_funcall(mod, rb13_id_const_missing, 1, rb_id2sym(id)); }
VALUE rb_const_get(VALUE mod, ID id) {
    int found;
    VALUE v = rb13_const_lookup(mod, id, 1, 0, &found);
    if (!found && BUILTIN_TYPE(mod) == T_MODULE) v = rb13_const_lookup(rb_cObject, id, 1, 0, &found);
    return found ? v : const_missing(mod, id);
}
VALUE rb_const_get_at(VALUE mod, ID id) {
    int found;
    VALUE v = rb13_const_lookup(mod, id, 0, 0, &found);
    return found ? v : const_missing(mod, id);
}
VALUE rb_const_get_from(VALUE mod, ID id) {
    int found;
    VALUE v = rb13_const_lookup(mod, id, 1, 1, &found);
    return found ? v : const_missing(mod, id);
}
VALUE rb13_const_lex(VALUE cref, ID id) {
    int found;
    for (VALUE c = cref; c && !NIL_P(c); c = RIMEMO(c)->b) {
        VALUE k = RIMEMO(c)->a;
        if (!RIMEMO(c)->b) break;   /* o cref do topo (Object) fica para a busca por ancestrais */
        VALUE v = rb13_const_lookup(k, id, 0, 0, &found);
        if (found) return v;
    }
    VALUE k = cref && !NIL_P(cref) ? RIMEMO(cref)->a : rb_cObject;
    VALUE v = rb13_const_lookup(k, id, 1, 0, &found);
    if (found) return v;
    if (BUILTIN_TYPE(k) == T_MODULE || (RBASIC(k)->flags & FL_SINGLETON)) {
        v = rb13_const_lookup(rb_cObject, id, 1, 0, &found);
        if (found) return v;
    }
    return const_missing(k, id);
}
void rb_const_set(VALUE mod, ID id, VALUE val) {
    /* sem checar o nome, como o CRuby: Module#const_set valida antes, e o runtime define "fatal" assim */
    rb13_check_frozen(mod);
    rclass_ext *x = ext_of(mod);
    if (!x->const_tbl) x->const_tbl = st_init_numtable();
    st_data_t old;
    if (st_lookup(x->const_tbl, (st_data_t)id, &old) && (VALUE)old != AUTOLOAD_MARK && vm_ready) {
        if (mod == rb_cObject) rb_warn("already initialized constant %s", rb_id2name(id));
        else rb_warn("already initialized constant %s::%s", RSTRING_PTR(rb_class_path(mod)), rb_id2name(id));
    }
    st_insert(x->const_tbl, (st_data_t)id, (st_data_t)val);
    if (!SPECIAL_CONST_P(val) && (BUILTIN_TYPE(val) == T_CLASS || BUILTIN_TYPE(val) == T_MODULE) &&
        NIL_P(rb_class_path_cached(val)) && !(RBASIC(val)->flags & FL_SINGLETON))
        rb_set_class_path_string(val, mod, rb_id2str(id));
}
void rb_define_const(VALUE mod, const char *name, VALUE val) {
    ID id = rb_intern(name);
    if (!rb_is_const_id(id)) rb_warn("rb_define_const: invalid name `%s' for constant", name);
    rb_const_set(mod, id, val);
}
void rb_define_global_const(const char *name, VALUE val) { rb_define_const(rb_cObject, name, val); }
int rb_const_defined(VALUE mod, ID id) {
    int found;
    rb13_const_lookup(mod, id, 1, 0, &found);
    if (!found && BUILTIN_TYPE(mod) == T_MODULE) rb13_const_lookup(rb_cObject, id, 1, 0, &found);
    if (!found && !NIL_P(rb_autoload_p(mod, id))) return 1;
    return found;
}
int rb_const_defined_at(VALUE mod, ID id) {
    rclass_ext *x = RCLASS_EXT(mod);
    st_data_t v;
    return x && x->const_tbl && st_lookup(x->const_tbl, (st_data_t)id, &v);
}
int rb_const_defined_from(VALUE mod, ID id) {
    for (VALUE k = mod; k; k = RCLASS_SUPER_RAW(k)) {
        if (k == rb_cObject && mod != rb_cObject) break;
        rclass_ext *x = RCLASS_EXT(k);
        st_data_t v;
        if (x && x->const_tbl && st_lookup(x->const_tbl, (st_data_t)id, &v)) return 1;
    }
    return 0;
}
VALUE rb_const_remove(VALUE mod, ID id) {
    rb13_check_frozen(mod);
    rclass_ext *x = RCLASS_EXT(mod);
    st_data_t k = (st_data_t)id, v;
    if (!x || !x->const_tbl || !st_delete(x->const_tbl, &k, &v)) {
        if (rb_const_defined(mod, id)) rb_name_error(id, "cannot remove %s::%s", RSTRING_PTR(rb_class_path(mod)), rb_id2name(id));
        rb_name_error(id, "constant %s::%s not defined", RSTRING_PTR(rb_class_path(mod)), rb_id2name(id));
    }
    if ((VALUE)v == AUTOLOAD_MARK) return Qnil;
    return (VALUE)v;
}
VALUE rb_mod_remove_const(VALUE mod, VALUE name) {
    ID id = rb_check_id(&name);
    if (!id) rb_name_error_str(name, "constant %s::%s not defined", RSTRING_PTR(rb_class_path(mod)), RSTRING_PTR(name));
    return rb_const_remove(mod, id);
}
static void const_names(VALUE k, st_table *t) {
    rclass_ext *x = RCLASS_EXT(k);
    if (!x || !x->const_tbl) return;
    st_data_t id, v;
    st_index_t i = 0;
    while (rb13_st_next(x->const_tbl, &i, &id, &v)) {
        if (x->const_priv && x->const_priv != (st_table *)1 && st_lookup(x->const_priv, id, NULL)) continue;
        if (!st_lookup(t, id, NULL)) st_insert(t, id, 1);
    }
}
void *rb_mod_const_at(VALUE mod, void *data) {
    st_table *t = data ? data : st_init_numtable();
    const_names(mod, t);
    return t;
}
void *rb_mod_const_of(VALUE mod, void *data) {
    st_table *t = data ? data : st_init_numtable();
    for (VALUE k = mod; k; k = RCLASS_SUPER_RAW(k)) {
        if (k == rb_cObject && mod != rb_cObject) break;
        const_names(k, t);
    }
    return t;
}
VALUE rb_const_list(void *data) {
    st_table *t = data;
    VALUE a = rb_ary_new();
    if (!t) return a;
    st_data_t k;
    st_index_t i = 0;
    while (rb13_st_next(t, &i, &k, NULL)) rb_ary_push(a, rb_id2sym((ID)k));
    st_free_table(t);
    return a;
}
VALUE rb_mod_constants(int argc, const VALUE *argv, VALUE mod) {
    rb13_check_arity(argc, 0, 1);
    int inherit = argc == 0 || RTEST(argv[0]);
    return rb_const_list(inherit ? rb_mod_const_of(mod, 0) : rb_mod_const_at(mod, 0));
}
void rb13_private_constant(VALUE mod, ID id) {
    rclass_ext *x = ext_of(mod);
    if (!x->const_priv || x->const_priv == (st_table *)1) x->const_priv = st_init_numtable();
    st_insert(x->const_priv, (st_data_t)id, 1);
}
void rb_clear_constant_cache(void) { extern unsigned rb13_const_serial; rb13_const_serial++; }
unsigned rb13_const_serial = 1;

/* variáveis de classe */
static VALUE cvar_owner(VALUE klass, ID id, VALUE *val) {
    VALUE start = klass;
    if (RBASIC(klass)->flags & FL_SINGLETON) {
        VALUE a = RCLASS_EXT(klass)->attached;
        if (!SPECIAL_CONST_P(a) && (BUILTIN_TYPE(a) == T_CLASS || BUILTIN_TYPE(a) == T_MODULE)) start = a;
    }
    for (VALUE k = start; k; k = RCLASS_SUPER_RAW(k)) {
        rclass_ext *x = RCLASS_EXT(k);
        st_data_t v;
        if (x && x->iv_tbl && st_lookup(x->iv_tbl, (st_data_t)id, &v)) {
            if (val) *val = (VALUE)v;
            return BUILTIN_TYPE(k) == T_ICLASS ? x->attached : k;
        }
    }
    return 0;
}
VALUE rb_cvar_get(VALUE klass, ID id) {
    VALUE v;
    if (!cvar_owner(klass, id, &v))
        rb_name_error(id, "uninitialized class variable %s in %s", rb_id2name(id), RSTRING_PTR(rb_class_path(klass)));
    return v;
}
void rb_cvar_set(VALUE klass, ID id, VALUE val) {
    VALUE owner = cvar_owner(klass, id, NULL);
    VALUE target = owner ? owner : klass;
    if (RBASIC(target)->flags & FL_SINGLETON) {
        VALUE a = RCLASS_EXT(target)->attached;
        if (!SPECIAL_CONST_P(a) && (BUILTIN_TYPE(a) == T_CLASS || BUILTIN_TYPE(a) == T_MODULE)) target = a;
    }
    rb13_check_frozen(target);
    rclass_ext *x = ext_of(target);
    if (!x->iv_tbl) x->iv_tbl = st_init_numtable();
    st_insert(x->iv_tbl, (st_data_t)id, (st_data_t)val);
}
VALUE rb_cvar_defined(VALUE klass, ID id) { return RB_BOOL(cvar_owner(klass, id, NULL) != 0); }
VALUE rb_cv_get(VALUE klass, const char *name) { return rb_cvar_get(klass, rb_intern(name)); }
void rb_cv_set(VALUE klass, const char *name, VALUE v) { rb_cvar_set(klass, rb_intern(name), v); }
void rb_define_class_variable(VALUE klass, const char *name, VALUE v) {
    ID id = rb_intern(name);
    if (!rb_is_class_id(id)) rb_name_error(id, "wrong class variable name %s", name);
    rb_cvar_set(klass, id, v);
}
VALUE rb_mod_class_variables(int argc, const VALUE *argv, VALUE mod) {
    rb13_check_arity(argc, 0, 1);
    int inherit = argc == 0 || RTEST(argv[0]);
    VALUE a = rb_ary_new();
    for (VALUE k = mod; k; k = inherit ? RCLASS_SUPER_RAW(k) : 0) {
        rclass_ext *x = RCLASS_EXT(k);
        if (x && x->iv_tbl) {
            st_data_t id;
            st_index_t i = 0;
            while (rb13_st_next(x->iv_tbl, &i, &id, NULL))
                if (rb_is_class_id((ID)id) && !RTEST(rb_ary_includes(a, rb_id2sym((ID)id)))) rb_ary_push(a, rb_id2sym((ID)id));
        }
        if (!inherit) break;
    }
    return a;
}
VALUE rb_mod_remove_cvar(VALUE mod, VALUE name) {
    ID id = rb_check_id(&name);
    rclass_ext *x = RCLASS_EXT(mod);
    st_data_t k = (st_data_t)id, v;
    if (!id || !x->iv_tbl || !st_delete(x->iv_tbl, &k, &v))
        rb_name_error_str(name, "class variable %s not defined for %s", RSTRING_PTR(rb_obj_as_string(name)),
                          RSTRING_PTR(rb_class_path(mod)));
    return (VALUE)v;
}

/* ------------------------------------------------------------------ globais */
struct rb_global_variable;
typedef VALUE gv_getter(ID, void *, struct rb_global_variable *);
typedef void gv_setter(VALUE, ID, void *, struct rb_global_variable *);
typedef void gv_marker(VALUE *);
struct rb_global_variable { ID id; void *data; gv_getter *getter; gv_setter *setter; gv_marker *marker; int block_trace; VALUE traces; };
static st_table *gvars;
VALUE rb_gvar_undef_getter(ID id, void *data, struct rb_global_variable *gvar) {
    (void)data; (void)gvar;
    (void)id;
    return Qnil;
}
void rb_gvar_val_setter(VALUE val, ID id, void *data, struct rb_global_variable *gvar);
gv_getter rb_gvar_val_getter;
void rb_gvar_undef_setter(VALUE val, ID id, void *data, struct rb_global_variable *gvar) {
    (void)id; (void)data;
    gvar->getter = rb_gvar_val_getter;
    gvar->setter = rb_gvar_val_setter;
    gvar->data = (void *)val;
}
void rb_gvar_undef_marker(VALUE *var) { (void)var; }
VALUE rb_gvar_val_getter(ID id, void *data, struct rb_global_variable *gvar) { (void)id; (void)gvar; return (VALUE)data; }
void rb_gvar_val_setter(VALUE val, ID id, void *data, struct rb_global_variable *gvar) { (void)id; (void)data; gvar->data = (void *)val; }
void rb_gvar_val_marker(VALUE *var) { rb_gc_mark_maybe((VALUE)var); }
VALUE rb_gvar_var_getter(ID id, void *data, struct rb_global_variable *gvar) {
    (void)id; (void)gvar;
    return data ? *(VALUE *)data : Qnil;
}
void rb_gvar_var_setter(VALUE val, ID id, void *data, struct rb_global_variable *gvar) { (void)id; (void)gvar; *(VALUE *)data = val; }
void rb_gvar_var_marker(VALUE *var) { if (var) rb_gc_mark_maybe(*var); }
void rb_gvar_readonly_setter(VALUE val, ID id, void *data, struct rb_global_variable *gvar) {
    (void)val; (void)data; (void)gvar;
    rb_name_error(id, "%s is a read-only variable", rb_id2name(id));
}
static struct rb_global_variable *gvar_entry(ID id, int create) {
    if (!gvars) gvars = st_init_numtable();
    st_data_t v;
    if (st_lookup(gvars, (st_data_t)id, &v)) return (struct rb_global_variable *)v;
    if (!create) return NULL;
    struct rb_global_variable *g = calloc(1, sizeof *g);
    g->id = id;
    g->getter = rb_gvar_undef_getter;
    g->setter = rb_gvar_undef_setter;
    g->marker = rb_gvar_undef_marker;
    g->traces = 0;
    st_insert(gvars, (st_data_t)id, (st_data_t)g);
    return g;
}
static ID gvar_id(const char *name) {
    if (name[0] == '$') return rb_intern(name);
    char buf[256];
    snprintf(buf, sizeof buf, "$%s", name);
    return rb_intern(buf);
}
void rb_define_hooked_variable(const char *name, VALUE *var, VALUE (*getter)(), void (*setter)()) {
    struct rb_global_variable *g = gvar_entry(gvar_id(name), 1);
    g->data = var;
    g->getter = getter ? (gv_getter *)getter : rb_gvar_var_getter;
    g->setter = setter ? (gv_setter *)setter : rb_gvar_var_setter;
    g->marker = rb_gvar_var_marker;
}
void rb_define_variable(const char *name, VALUE *var) { rb_define_hooked_variable(name, var, NULL, NULL); }
void rb_define_readonly_variable(const char *name, const VALUE *var) {
    rb_define_hooked_variable(name, (VALUE *)var, NULL, (void (*)())rb_gvar_readonly_setter);
}
void rb_define_virtual_variable(const char *name, VALUE (*getter)(), void (*setter)()) {
    struct rb_global_variable *g = gvar_entry(gvar_id(name), 1);
    g->data = NULL;
    g->getter = getter ? (gv_getter *)getter : rb_gvar_val_getter;
    g->setter = setter ? (gv_setter *)setter : rb_gvar_readonly_setter;
    g->marker = rb_gvar_undef_marker;
}
VALUE rb13_gvar_get(ID id) {
    struct rb_global_variable *g = gvar_entry(id, 0);
    if (!g) return Qnil;
    return g->getter(id, g->data, g);
}
VALUE rb13_gvar_set(ID id, VALUE v) {
    struct rb_global_variable *g = gvar_entry(id, 1);
    g->setter(v, id, g->data, g);
    if (g->traces && !g->block_trace) {
        g->block_trace = 1;
        VALUE tr = rb_ary_dup(g->traces);
        for (long i = 0; i < RARRAY_LEN(tr); i++) {
            VALUE c = RARRAY_AREF(tr, i);
            if (STRING_P(c)) rb_eval_string(RSTRING_PTR(rb13_str_cstr(c)));
            else rb_funcall(c, rb13_id_call, 1, v);
        }
        g->block_trace = 0;
    }
    return v;
}
int rb13_gvar_defined(ID id) {
    struct rb_global_variable *g = gvar_entry(id, 0);
    return g && g->getter != rb_gvar_undef_getter;
}
VALUE rb_gv_get(const char *name) { return rb13_gvar_get(gvar_id(name)); }
VALUE rb_gv_set(const char *name, VALUE v) { return rb13_gvar_set(gvar_id(name), v); }
void rb_alias_variable(ID name1, ID name2) {
    struct rb_global_variable *g2 = gvar_entry(name2, 1);
    if (!gvars) gvars = st_init_numtable();
    st_insert(gvars, (st_data_t)name1, (st_data_t)g2);
}
VALUE rb_f_global_variables(void) {
    VALUE a = rb_ary_new();
    if (!gvars) return a;
    st_data_t k;
    st_index_t i = 0;
    while (rb13_st_next(gvars, &i, &k, NULL)) rb_ary_push(a, rb_id2sym((ID)k));
    static const char *nth[] = {"$1", "$2", "$3", "$4", "$5", "$6", "$7", "$8", "$9", 0};
    VALUE m = rb_backref_get();
    if (!NIL_P(m)) {
        extern long rb13_match_nregs(VALUE m);
        long n = rb13_match_nregs(m);
        for (long j = 1; j < n && j <= 9; j++) rb_ary_push(a, rb_id2sym(rb_intern(nth[j - 1])));
    }
    return a;
}
VALUE rb_f_trace_var(int argc, const VALUE *argv) {
    rb13_check_arity(argc, 1, 2);
    VALUE cmd = argc > 1 ? argv[1] : (rb_block_given_p() ? rb_block_proc() : Qnil);
    ID id = rb_to_id(argv[0]);
    struct rb_global_variable *g = gvar_entry(id, 0);
    if (!g) rb_name_error(id, "undefined global variable %s", rb_id2name(id));
    if (NIL_P(cmd)) {
        extern VALUE rb_f_untrace_var(int, const VALUE *);
        return rb_f_untrace_var(argc, argv);
    }
    if (!g->traces) { g->traces = rb_ary_new(); rb_gc_register_mark_object(g->traces); }
    rb_ary_unshift(g->traces, cmd);
    return Qnil;
}
VALUE rb_f_untrace_var(int argc, const VALUE *argv) {
    rb13_check_arity(argc, 1, 2);
    ID id = rb_to_id(argv[0]);
    struct rb_global_variable *g = gvar_entry(id, 0);
    if (!g) rb_name_error(id, "undefined global variable %s", rb_id2name(id));
    if (!g->traces) return argc > 1 ? Qnil : rb_ary_new();
    if (argc > 1) {
        VALUE r = rb_ary_delete(g->traces, argv[1]);
        return NIL_P(r) ? Qnil : rb_ary_new_from_args(1, r);
    }
    VALUE r = rb_ary_dup(g->traces);
    rb_ary_clear(g->traces);
    return r;
}

/* ------------------------------------------------------------------ raízes da VM */
static int gv_mark_i(st_data_t k, st_data_t v, st_data_t a) {
    (void)k; (void)a;
    struct rb_global_variable *g = (struct rb_global_variable *)v;
    if (g->getter == rb_gvar_val_getter) rb_gc_mark_maybe((VALUE)g->data);
    else if (g->marker == rb_gvar_var_marker && g->data) rb_gc_mark_maybe(*(VALUE *)g->data);
    rb_gc_mark(g->traces);
    return ST_CONTINUE;
}
void rb13_mark_vm_roots(void) {
    for (long i = 0; i < nclasses; i++) rb_gc_mark(allclasses[i]);
    for (long i = 0; i < nsyms; i++) if (syms[i].str) rb_gc_mark(syms[i].str);
    if (gvars) st_foreach(gvars, (int (*)())gv_mark_i, 0);
    rb_gc_mark(rb13_top_self);
    for (catchent *c = catches; c; c = c->prev) rb_gc_mark(c->tag);
}

/* ------------------------------------------------------------------ inicialização */
void rb13_vm_boot(void *stack_base) {
    if (rb13_main_th) return;
    gvl_init();
    main_thread.status = 0;
    main_thread.errinfo = Qnil;
    main_thread.value = Qnil;
    main_thread.exc = Qnil;
    main_thread.proc = Qnil;
    main_thread.args = Qnil;
    main_thread.pending_exc = Qnil;
    main_thread.name = Qnil;
    main_thread.group = Qnil;
    main_thread.stack_base = stack_base;
    main_thread.pth = pthread_self();
    main_thread.report_on_exc = 1;
    pthread_cond_init(&main_thread.cond, NULL);
    rb13_main_th = rb13_th = &main_thread;
    rb13_threads = &main_thread;
    gvl_owned = 1;
    init_ids();
    rb_cBasicObject = rb13_class_boot(0, T_CLASS);
    rb_cObject = rb13_class_boot(rb_cBasicObject, T_CLASS);
    rb_cModule = rb13_class_boot(rb_cObject, T_CLASS);
    rb_cClass = rb13_class_boot(rb_cModule, T_CLASS);
    RBASIC(rb_cBasicObject)->klass = RBASIC(rb_cObject)->klass = RBASIC(rb_cModule)->klass = RBASIC(rb_cClass)->klass = rb_cClass;
    make_metaclass(rb_cBasicObject);
    make_metaclass(rb_cObject);
    make_metaclass(rb_cModule);
    make_metaclass(rb_cClass);
    rb_const_set(rb_cObject, rb_intern("BasicObject"), rb_cBasicObject);
    rb_const_set(rb_cObject, rb_intern("Object"), rb_cObject);
    rb_const_set(rb_cObject, rb_intern("Module"), rb_cModule);
    rb_const_set(rb_cObject, rb_intern("Class"), rb_cClass);
    rb_mKernel = rb_define_module("Kernel");
    rb_include_module(rb_cObject, rb_mKernel);
    add_subclass(rb_cBasicObject, rb_cObject);
    add_subclass(rb_cObject, rb_cModule);
    add_subclass(rb_cModule, rb_cClass);
}
void rb13_vm_set_ready(int r) { vm_ready = r; }
void rb13_thread_register(rb13_thread_t *t) {
    t->next = rb13_threads;
    rb13_threads = t;
}
void rb13_thread_unregister(rb13_thread_t *t) {
    for (rb13_thread_t **p = &rb13_threads; *p; p = &(*p)->next)
        if (*p == t) { *p = t->next; return; }
}
void rb13_proc_set_lambda(VALUE proc, int l) {
    rb13_proc_t *p = rb_check_typeddata(proc, &rb13_proc_type);
    p->lambda = l;
    p->blk.lambda = l;
}
