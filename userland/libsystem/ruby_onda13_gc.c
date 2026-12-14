/*
 * mOS libSystem — Ruby.framework (onda 13): heap de objetos e coletor de lixo. Páginas de slots de 48 bytes
 * (o maior RVALUE do mOS), lista livre, marcação com pilha explícita a partir das raízes (endereços registrados,
 * objetos de marca, tabelas da VM e varredura conservadora das pilhas de máquina de cada thread, com os
 * registradores salvos por _setjmp) e varredura que libera os buffers de cada tipo. Não é geracional nem move
 * objetos: o write barrier só precisa existir (rb_gc_writebarrier não tem invariante a manter) e o object_id é o
 * endereço. Finalizadores (ObjectSpace.define_finalizer) rodam depois da varredura. ruby_xmalloc e família.
 */
#include "ruby_onda13.h"

#define SLOT 48
#define PAGE_SLOTS 1024
typedef struct { char *base; } page_t;
static page_t *pages;
static long npages, cpages;
static VALUE freelist;
static int gc_disabled, gc_running;
static long gc_count, live_slots, total_alloc, total_freed, alloc_since_gc, minor_count;
static long malloc_increase, malloc_limit = 16 * 1024 * 1024;
static long gc_threshold = 200000;
static VALUE **reg_addrs;
static long nreg, creg;
static VALUE *mark_objs;
static long nmark_objs, cmark_objs;
static VALUE *mstack;
static long msp, mcap;
static st_table *finalizers;       /* obj -> Array de procs */
static VALUE deferred_final;       /* [[id, [procs]], ...] */
static int during_final;
static VALUE latest_gc_by;
long rb13_unprotect_count;

void rb13_mark_vm_roots(void);
void rb13_free_generic_ivar(VALUE obj);
void rb13_mark_generic_ivar(VALUE obj);
void rb13_reg_free(struct re_pattern_buffer *re);
void rb13_region_free(struct re_registers *r);
void rb13_io_fptr_free(rb_io_t *f);
void rb13_mark_io(rb_io_t *f);

/* ------------------------------------------------------------------ malloc */
void ruby_malloc_size_overflow(size_t count, size_t elsize) {
    rb_raise(rb_eArgError, "malloc: possible integer overflow (%lu*%lu)", (unsigned long)count, (unsigned long)elsize);
}
void rb_memerror(void) {
    static int dentro;
    if (dentro || !rb_eNoMemError) { rb13_io_write_fd(2, "[FATAL] failed to allocate memory\n", 34); exit(1); }
    dentro = 1;
    VALUE e = rb_exc_new_cstr(rb_eNoMemError, "failed to allocate memory");
    dentro = 0;
    rb_exc_raise(e);
}
static void *chk(void *p, size_t n) {
    if (!p && n) {
        /* tenta liberar memória antes de desistir, como o Ruby */
        extern void rb_gc(void);
        if (!gc_running) rb_gc();
        rb_memerror();
    }
    malloc_increase += (long)n;
    return p;
}
void *ruby_xmalloc(size_t n) { return chk(malloc(n ? n : 1), n ? n : 1); }
void *ruby_xmalloc_body(size_t n) { return ruby_xmalloc(n); }
void *ruby_xmalloc2(size_t n, size_t sz) {
    if (sz && n > (size_t)-1 / sz) ruby_malloc_size_overflow(n, sz);
    return ruby_xmalloc(n * sz);
}
void *ruby_xmalloc2_body(size_t n, size_t sz) { return ruby_xmalloc2(n, sz); }
void *ruby_xcalloc(size_t n, size_t sz) {
    if (sz && n > (size_t)-1 / sz) ruby_malloc_size_overflow(n, sz);
    return chk(calloc(n ? n : 1, sz ? sz : 1), n * sz);
}
void *ruby_xcalloc_body(size_t n, size_t sz) { return ruby_xcalloc(n, sz); }
void *ruby_xrealloc(void *p, size_t n) { return chk(realloc(p, n ? n : 1), n ? n : 1); }
void *ruby_xrealloc_body(void *p, size_t n) { return ruby_xrealloc(p, n); }
void *ruby_xrealloc2(void *p, size_t n, size_t sz) {
    if (sz && n > (size_t)-1 / sz) ruby_malloc_size_overflow(n, sz);
    return ruby_xrealloc(p, n * sz);
}
void *ruby_xrealloc2_body(void *p, size_t n, size_t sz) { return ruby_xrealloc2(p, n, sz); }
void ruby_xfree(void *p) { free(p); }
void *rb13_xmalloc(size_t n) { return ruby_xmalloc(n); }
void *rb13_xcalloc(size_t n, size_t m) { return ruby_xcalloc(n, m); }
void *rb13_xrealloc(void *p, size_t n) { return ruby_xrealloc(p, n); }
char *ruby_strdup(const char *s) {
    size_t n = strlen(s) + 1;
    char *d = ruby_xmalloc(n);
    memcpy(d, s, n);
    return d;
}
char *rb13_strdup(const char *s) { return ruby_strdup(s); }
void rb_gc_adjust_memory_usage(ssize_t_rb diff) { malloc_increase += diff; if (malloc_increase < 0) malloc_increase = 0; }

/* ------------------------------------------------------------------ páginas */
static void add_page(void) {
    char *b = calloc(PAGE_SLOTS, SLOT);
    if (!b) rb_memerror();
    if (npages == cpages) {
        cpages = cpages ? cpages * 2 : 16;
        pages = realloc(pages, sizeof(page_t) * (size_t)cpages);
    }
    long i = npages++;
    while (i > 0 && pages[i - 1].base > b) { pages[i] = pages[i - 1]; i--; }
    pages[i].base = b;
    for (long s = PAGE_SLOTS - 1; s >= 0; s--) {
        struct RBasic *o = (struct RBasic *)(b + s * SLOT);
        o->flags = 0;
        o->klass = freelist;
        freelist = (VALUE)o;
    }
}
int rb13_is_object(VALUE v) {
    if (SPECIAL_CONST_P(v) || (v & 7)) return 0;
    char *p = (char *)v;
    long lo = 0, hi = npages - 1;
    while (lo <= hi) {
        long m = (lo + hi) / 2;
        char *b = pages[m].base;
        if (p < b) hi = m - 1;
        else if (p >= b + PAGE_SLOTS * SLOT) lo = m + 1;
        else return ((p - b) % SLOT) == 0 && (RBASIC(v)->flags & T_MASK) != T_NONE;
    }
    return 0;
}

static void gc_maybe(void);
VALUE rb13_newobj(VALUE klass, VALUE flags) {
    if (!freelist || alloc_since_gc > gc_threshold) gc_maybe();
    if (!freelist) add_page();
    VALUE o = freelist;
    freelist = RBASIC(o)->klass;
    memset((void *)o, 0, SLOT);
    RBASIC(o)->flags = flags;
    RBASIC(o)->klass = klass;
    live_slots++;
    total_alloc++;
    alloc_since_gc++;
    return o;
}
VALUE rb_newobj(void) { return rb13_newobj(0, T_OBJECT); }
VALUE rb_newobj_of(VALUE klass, VALUE flags) { return rb13_newobj(klass, flags); }
VALUE rb_obj_setup(VALUE obj, VALUE klass, VALUE type) {
    RBASIC(obj)->flags = type;
    RBASIC(obj)->klass = klass;
    return obj;
}
VALUE rb_obj_hide(VALUE obj) {
    if (!SPECIAL_CONST_P(obj)) RBASIC(obj)->klass = 0;
    return obj;
}
VALUE rb_obj_reveal(VALUE obj, VALUE klass) {
    if (!SPECIAL_CONST_P(obj)) RBASIC(obj)->klass = klass;
    return obj;
}
VALUE rb13_imemo_new(int type, VALUE a, VALUE b, VALUE c, VALUE d) {
    VALUE o = rb13_newobj(0, T_IMEMO | ((VALUE)type << FL_USHIFT));
    RIMEMO(o)->a = a; RIMEMO(o)->b = b; RIMEMO(o)->c = c; RIMEMO(o)->d = d;
    return o;
}

/* ------------------------------------------------------------------ dados */
VALUE rb_data_object_wrap(VALUE klass, void *datap, void (*dmark)(void *), void (*dfree)(void *)) {
    VALUE o = rb13_newobj(klass, T_DATA);
    RDATA(o)->dmark = dmark;
    RDATA(o)->dfree = dfree;
    RDATA(o)->data = datap;
    return o;
}
VALUE rb_data_object_alloc(VALUE klass, void *datap, void (*dmark)(void *), void (*dfree)(void *)) {
    return rb_data_object_wrap(klass, datap, dmark, dfree);
}
VALUE rb_data_object_zalloc(VALUE klass, size_t size, void (*dmark)(void *), void (*dfree)(void *)) {
    VALUE o = rb_data_object_wrap(klass, 0, dmark, dfree);
    RDATA(o)->data = ruby_xcalloc(1, size);
    return o;
}
VALUE rb_data_typed_object_wrap(VALUE klass, void *datap, const rb_data_type_t *type) {
    VALUE o = rb13_newobj(klass, T_DATA | (type->flags & FL_WB_PROTECTED));
    RTYPEDDATA(o)->type = type;
    RTYPEDDATA(o)->typed_flag = 1;
    RTYPEDDATA(o)->data = datap;
    return o;
}
VALUE rb_data_typed_object_alloc(VALUE klass, void *datap, const rb_data_type_t *type) {
    return rb_data_typed_object_wrap(klass, datap, type);
}
VALUE rb_data_typed_object_zalloc(VALUE klass, size_t size, const rb_data_type_t *type) {
    VALUE o = rb_data_typed_object_wrap(klass, 0, type);
    RTYPEDDATA(o)->data = ruby_xcalloc(1, size);
    return o;
}
int rb_typeddata_inherited_p(const rb_data_type_t *child, const rb_data_type_t *parent) {
    for (; child; child = child->parent) if (child == parent) return 1;
    return 0;
}
int rb_typeddata_is_kind_of(VALUE obj, const rb_data_type_t *type) {
    if (SPECIAL_CONST_P(obj) || BUILTIN_TYPE(obj) != T_DATA || !RTYPEDDATA_P(obj)) return 0;
    return rb_typeddata_inherited_p(RTYPEDDATA(obj)->type, type);
}
void *rb_check_typeddata(VALUE obj, const rb_data_type_t *type) {
    if (SPECIAL_CONST_P(obj) || BUILTIN_TYPE(obj) != T_DATA || !RTYPEDDATA_P(obj))
        rb_raise(rb_eTypeError, "wrong argument type %s (expected %s)", rb_obj_classname(obj), type->wrap_struct_name);
    if (!rb_typeddata_inherited_p(RTYPEDDATA(obj)->type, type))
        rb_raise(rb_eTypeError, "wrong argument type %s (expected %s)", RTYPEDDATA(obj)->type->wrap_struct_name,
                 type->wrap_struct_name);
    return RTYPEDDATA(obj)->data;
}

/* buffers temporários (ALLOCV): o IMEMO guarda o ponteiro e o *store o mantém vivo */
void *rb_alloc_tmp_buffer(volatile VALUE *store, long len) {
    if (len < 0) rb_raise(rb_eArgError, "negative buffer size (or size too big)");
    void *p = ruby_xmalloc((size_t)len);
    *store = rb13_imemo_new(IMEMO_TMPBUF, (VALUE)p, (VALUE)len, 0, 0);
    return p;
}
void *rb_alloc_tmp_buffer_with_count(volatile VALUE *store, size_t len, size_t count) {
    (void)count;
    return rb_alloc_tmp_buffer(store, (long)len);
}
void rb_free_tmp_buffer(volatile VALUE *store) {
    VALUE s = *store;
    *store = 0;
    if (s && !SPECIAL_CONST_P(s) && BUILTIN_TYPE(s) == T_IMEMO && IMEMO_TYPE(s) == IMEMO_TMPBUF) {
        free((void *)RIMEMO(s)->a);
        RIMEMO(s)->a = 0;
    }
}
void rb_mem_clear(VALUE *mem, long size) { while (size-- > 0) *mem++ = Qnil; }

/* ------------------------------------------------------------------ raízes */
void rb_gc_register_address(VALUE *addr) {
    if (nreg == creg) { creg = creg ? creg * 2 : 64; reg_addrs = realloc(reg_addrs, sizeof(VALUE *) * (size_t)creg); }
    reg_addrs[nreg++] = addr;
}
void rb_gc_unregister_address(VALUE *addr) {
    for (long i = 0; i < nreg; i++)
        if (reg_addrs[i] == addr) { reg_addrs[i] = reg_addrs[--nreg]; return; }
}
void rb_global_variable(VALUE *addr) { rb_gc_register_address(addr); }
void rb13_register_root(VALUE *p) { rb_gc_register_address(p); }
void rb_gc_register_mark_object(VALUE obj) {
    if (nmark_objs == cmark_objs) {
        cmark_objs = cmark_objs ? cmark_objs * 2 : 64;
        mark_objs = realloc(mark_objs, sizeof(VALUE) * (size_t)cmark_objs);
    }
    mark_objs[nmark_objs++] = obj;
}

/* ------------------------------------------------------------------ marcação */
static void push(VALUE v) {
    if (msp == mcap) { mcap = mcap ? mcap * 2 : 4096; mstack = realloc(mstack, sizeof(VALUE) * (size_t)mcap); }
    mstack[msp++] = v;
}
void rb_gc_mark(VALUE v) {
    if (SPECIAL_CONST_P(v)) return;
    if (RBASIC(v)->flags & FL_MARK) return;
    if ((RBASIC(v)->flags & T_MASK) == T_NONE) return;
    RBASIC(v)->flags |= FL_MARK;
    push(v);
}
void rb13_gc_mark(VALUE v) { rb_gc_mark(v); }
void rb_gc_mark_maybe(VALUE v) {
    if (rb13_is_object(v)) rb_gc_mark(v);
}
void rb_gc_mark_locations(const VALUE *start, const VALUE *end) {
    for (const VALUE *p = start; p < end; p++) rb_gc_mark_maybe(*p);
}
void rb13_mark_ptr(VALUE *p, long n) { for (long i = 0; i < n; i++) rb_gc_mark(p[i]); }
static int mark_val_i(st_data_t k, st_data_t v, st_data_t a) { (void)k; (void)a; rb_gc_mark((VALUE)v); return ST_CONTINUE; }
static int mark_kv_i(st_data_t k, st_data_t v, st_data_t a) { (void)a; rb_gc_mark((VALUE)k); rb_gc_mark((VALUE)v); return ST_CONTINUE; }
static int mark_key_i(st_data_t k, st_data_t v, st_data_t a) { (void)v; (void)a; rb_gc_mark((VALUE)k); return ST_CONTINUE; }
void rb_mark_tbl(st_table *t) { if (t) st_foreach(t, (int (*)())mark_val_i, 0); }
void rb_mark_hash(st_table *t) { if (t) st_foreach(t, (int (*)())mark_kv_i, 0); }
void rb_mark_set(st_table *t) { if (t) st_foreach(t, (int (*)())mark_key_i, 0); }
static int mark_me_i(st_data_t k, st_data_t v, st_data_t a) {
    (void)k; (void)a;
    rb_me_t *me = (rb_me_t *)v;
    rb_gc_mark(me->owner);
    rb_gc_mark(me->proc);
    return ST_CONTINUE;
}
static void mark_children(VALUE v) {
    rb_gc_mark(RBASIC(v)->klass);
    if (RBASIC(v)->flags & FL_EXIVAR) rb13_mark_generic_ivar(v);
    switch (BUILTIN_TYPE(v)) {
    case T_OBJECT:
        rb13_mark_ptr(ROBJECT(v)->as.heap.ivptr, ROBJECT(v)->as.heap.numiv);
        break;
    case T_CLASS: case T_MODULE: case T_ICLASS: {
        rb_gc_mark(RCLASS(v)->super);
        rclass_ext *x = RCLASS_EXT(v);
        if (!x) break;
        if (BUILTIN_TYPE(v) != T_ICLASS) {
            if (x->m_tbl) st_foreach(x->m_tbl, (int (*)())mark_me_i, 0);
            rb_mark_tbl(x->const_tbl);
            rb_mark_tbl(x->iv_tbl);
        }
        rb_gc_mark(x->attached);
        rb_gc_mark(x->origin);
        rb_gc_mark(x->path);
        rb_gc_mark(x->subclasses);
        break;
    }
    case T_ARRAY:
        rb13_mark_ptr(RARRAY_PTR(v), RARRAY_LEN(v));
        break;
    case T_HASH:
        rb_mark_hash(RHASH(v)->tbl);
        rb_gc_mark(RHASH(v)->ifnone);
        break;
    case T_STRUCT:
        rb13_mark_ptr(RSTRUCT(v)->ptr, RSTRUCT(v)->len);
        break;
    case T_RATIONAL: case T_COMPLEX:
        rb_gc_mark(((struct RRational *)v)->num);
        rb_gc_mark(((struct RRational *)v)->den);
        break;
    case T_REGEXP:
        rb_gc_mark(RREGEXP(v)->src);
        break;
    case T_MATCH:
        rb_gc_mark(RMATCH(v)->str);
        rb_gc_mark(RMATCH(v)->regexp);
        break;
    case T_SYMBOL:
        rb_gc_mark(((struct RImemo *)v)->a);
        break;
    case T_FILE:
        if (RFILE(v)->fptr) rb13_mark_io(RFILE(v)->fptr);
        break;
    case T_DATA:
        if (RTYPEDDATA_P(v)) {
            if (RTYPEDDATA(v)->type->function.dmark && RTYPEDDATA(v)->data) RTYPEDDATA(v)->type->function.dmark(RTYPEDDATA(v)->data);
        } else if (RDATA(v)->dmark && RDATA(v)->data) {
            RDATA(v)->dmark(RDATA(v)->data);
        }
        break;
    case T_IMEMO:
        switch (IMEMO_TYPE(v)) {
        case IMEMO_ENV:
            rb13_mark_ptr((VALUE *)RIMEMO(v)->a, (long)RIMEMO(v)->b);
            rb_gc_mark(RIMEMO(v)->c);
            rb_gc_mark(RIMEMO(v)->d);
            break;
        case IMEMO_CREF:
            rb_gc_mark(RIMEMO(v)->a);
            rb_gc_mark(RIMEMO(v)->b);
            break;
        case IMEMO_IFUNC:
            rb_gc_mark_maybe(RIMEMO(v)->b);   /* o dado de um bloco C pode ser um ponteiro qualquer */
            break;
        }
        break;
    default:
        break;
    }
}
static void drain(void) {
    while (msp > 0) mark_children(mstack[--msp]);
}
static void scan_range(void *a, void *b) {
    VALUE *s = a, *e = b;
    if (s > e) { VALUE *t = s; s = e; e = t; }
    s = (VALUE *)((uintptr_t)s & ~(uintptr_t)7);
    for (VALUE *p = s; p < e; p++) rb_gc_mark_maybe(*p);
}
__attribute__((noinline)) static void mark_current_stack(void) {
    rb13_jmpbuf regs;
    _setjmp(regs);   /* despeja os registradores salvos pelo chamado na pilha */
    scan_range(regs, (char *)regs + sizeof regs);
    volatile VALUE here = 0;
    if (rb13_th && rb13_th->stack_base) scan_range((void *)&here, rb13_th->stack_base);
}
static int final_mark_i(st_data_t k, st_data_t v, st_data_t a) { (void)k; (void)a; rb_gc_mark((VALUE)v); return ST_CONTINUE; }
static void mark_roots(void) {
    for (long i = 0; i < nreg; i++) rb_gc_mark_maybe(*reg_addrs[i]);
    for (long i = 0; i < nmark_objs; i++) rb_gc_mark(mark_objs[i]);
    if (finalizers) st_foreach(finalizers, (int (*)())final_mark_i, 0);
    rb_gc_mark(deferred_final);
    rb_gc_mark(latest_gc_by);
    rb13_mark_vm_roots();
    /* as fibras suspensas não são raízes: a pilha delas é varrida pelo objeto Fiber (rb13_gc_mark_thread) */
    for (rb13_thread_t *t = rb13_threads; t; t = t->next)
        if (!t->parent || t == rb13_th) rb13_gc_mark_thread(t);
    mark_current_stack();
}
void rb13_gc_mark_thread(rb13_thread_t *t) {
    rb_gc_mark(t->self); rb_gc_mark(t->errinfo); rb_gc_mark(t->value); rb_gc_mark(t->exc);
    rb_gc_mark(t->proc); rb_gc_mark(t->args); rb_gc_mark(t->pending_exc); rb_gc_mark(t->name); rb_gc_mark(t->group);
    rb_gc_mark(t->pend_val); rb_gc_mark(t->pend_target);
    if (t->locals) rb_mark_hash(t->locals);
    if (t != rb13_th && t->stack_saved && t->stack_base && t->status != 2) {
        scan_range(t->regs, (char *)t->regs + sizeof t->regs);
        scan_range(t->stack_saved, t->stack_base);
    }
}

/* ------------------------------------------------------------------ varredura */
static void obj_free(VALUE v) {
    VALUE fl = RBASIC(v)->flags;
    if (fl & FL_EXIVAR) rb13_free_generic_ivar(v);
    switch (fl & T_MASK) {
    case T_OBJECT:
        free(ROBJECT(v)->as.heap.ivptr);
        break;
    case T_STRING:
        if (fl & RSTRING_NOEMBED) free(RSTRING(v)->as.heap.ptr);
        break;
    case T_ARRAY:
        if (!(fl & RARRAY_EMBED_FLAG)) free(RARRAY(v)->as.heap.ptr);
        break;
    case T_HASH:
        st_free_table(RHASH(v)->tbl);
        break;
    case T_STRUCT:
        free(RSTRUCT(v)->ptr);
        break;
    case T_BIGNUM:
        free(RBIGNUM(v)->d);
        break;
    case T_REGEXP:
        if (RREGEXP(v)->ptr) rb13_reg_free(RREGEXP(v)->ptr);
        break;
    case T_MATCH:
        if (RMATCH(v)->regs) rb13_region_free(RMATCH(v)->regs);
        break;
    case T_FILE:
        if (RFILE(v)->fptr) rb13_io_fptr_free(RFILE(v)->fptr);
        break;
    case T_DATA: {
        void (*df)(void *);
        void *d;
        if (RTYPEDDATA_P(v)) { df = RTYPEDDATA(v)->type->function.dfree; d = RTYPEDDATA(v)->data; }
        else { df = RDATA(v)->dfree; d = RDATA(v)->data; }
        if (d) {
            if (df == RUBY_DEFAULT_FREE) free(d);
            else if (df) df(d);
        }
        break;
    }
    case T_IMEMO:
        if (IMEMO_TYPE(v) == IMEMO_ENV || IMEMO_TYPE(v) == IMEMO_TMPBUF) free((void *)RIMEMO(v)->a);
        break;
    default:
        break;
    }
}
static struct { VALUE id, procs; } *fpend;
static long nfpend, cfpend;
static void queue_finalizer(VALUE v) {
    st_data_t key = (st_data_t)v, procs;
    if (!finalizers || !st_delete(finalizers, &key, &procs)) return;
    if (nfpend == cfpend) { cfpend = cfpend ? cfpend * 2 : 16; fpend = realloc(fpend, sizeof *fpend * (size_t)cfpend); }
    fpend[nfpend].id = rb_obj_id(v);
    fpend[nfpend++].procs = (VALUE)procs;
}
static void sweep(void) {
    for (long p = 0; p < npages; p++) {
        char *b = pages[p].base;
        for (long s = 0; s < PAGE_SLOTS; s++) {
            VALUE v = (VALUE)(b + s * SLOT);
            VALUE fl = RBASIC(v)->flags;
            if ((fl & T_MASK) == T_NONE) continue;
            if (fl & FL_MARK) { RBASIC(v)->flags = fl & ~FL_MARK; continue; }
            if (fl & FL_FINALIZE) queue_finalizer(v);
            obj_free(v);
            RBASIC(v)->flags = 0;
            live_slots--;
            total_freed++;
        }
    }
}
static void rebuild_freelist(void) {
    freelist = 0;
    for (long p = npages - 1; p >= 0; p--) {
        char *b = pages[p].base;
        for (long s = PAGE_SLOTS - 1; s >= 0; s--) {
            VALUE v = (VALUE)(b + s * SLOT);
            if ((RBASIC(v)->flags & T_MASK) == T_NONE) { RBASIC(v)->klass = freelist; freelist = v; }
        }
    }
}
static void run_gc(VALUE why) {
    if (gc_running || !rb13_th) return;
    gc_running = 1;
    msp = 0;
    mark_roots();
    drain();
    sweep();
    rebuild_freelist();
    if (nfpend) {
        /* fora da varredura: agora pode alocar */
        if (!deferred_final) deferred_final = rb_ary_new();
        for (long i = 0; i < nfpend; i++) rb_ary_push(deferred_final, rb_assoc_new(fpend[i].id, fpend[i].procs));
        nfpend = 0;
    }
    gc_count++;
    alloc_since_gc = 0;
    malloc_increase = 0;
    latest_gc_by = why;
    /* limiar adaptativo: metade dos vivos ou o mínimo */
    gc_threshold = live_slots > 400000 ? live_slots / 2 : 200000;
    gc_running = 0;
    if (deferred_final && !during_final) {
        extern void rb_gc_finalize_deferred(void);
        rb_gc_finalize_deferred();
    }
}
static void gc_maybe(void) {
    if (gc_disabled || gc_running || !rb13_th || !rb13_th->stack_base || !rb13_ready()) return;
    if (alloc_since_gc < gc_threshold && malloc_increase < malloc_limit && freelist) return;
    if (alloc_since_gc < 10000 && freelist == 0 && npages < 8) return;
    run_gc(rb_id2sym(rb_intern("newobj")));
}
void rb_gc(void) {
    if (gc_disabled || !rb13_ready()) return;
    run_gc(rb_id2sym(rb_intern("method")));
}
VALUE rb_gc_start(void) {
    if (rb13_ready()) run_gc(rb_id2sym(rb_intern("method")));   /* GC.start roda mesmo com o GC desligado */
    return Qnil;
}
size_t rb_gc_count(void) { return (size_t)gc_count; }
VALUE rb_gc_enable(void) { int old = gc_disabled; gc_disabled = 0; return RB_BOOL(old); }
VALUE rb_gc_disable(void) { int old = gc_disabled; gc_disabled = 1; return RB_BOOL(old); }
int rb_during_gc(void) { return gc_running; }
void rb_gc_writebarrier(VALUE a, VALUE b) {
    /* coletor não geracional: não há conjunto lembrado a manter */
    (void)a; (void)b;
}
void rb_gc_writebarrier_unprotect(VALUE obj) {
    if (!SPECIAL_CONST_P(obj)) RBASIC(obj)->flags &= ~FL_WB_PROTECTED;
}
void rb_gc_unprotect_logging(void *objptr, const char *filename, int line) {
    (void)filename; (void)line;
    rb13_unprotect_count++;
    rb_gc_writebarrier_unprotect((VALUE)objptr);
}
void rb_gc_force_recycle(VALUE obj) {
    if (!rb13_is_object(obj) || gc_running) return;
    obj_free(obj);
    RBASIC(obj)->flags = 0;
    RBASIC(obj)->klass = freelist;
    freelist = obj;
    live_slots--;
    total_freed++;
}

/* ------------------------------------------------------------------ finalizadores */
VALUE rb_define_finalizer(VALUE obj, VALUE block) {
    rb13_check_frozen(obj);
    if (!rb_respond_to(block, rb13_id_call))
        rb_raise(rb_eArgError, "wrong type argument %s (should be callable)", rb_obj_classname(block));
    if (!finalizers) finalizers = st_init_numtable();
    st_data_t a;
    VALUE ary;
    if (st_lookup(finalizers, (st_data_t)obj, &a)) ary = (VALUE)a;
    else { ary = rb_ary_new(); st_insert(finalizers, (st_data_t)obj, (st_data_t)ary); }
    rb_ary_push(ary, block);
    RBASIC(obj)->flags |= FL_FINALIZE;
    return rb_ary_new_from_args(2, INT2FIX(0), block);
}
VALUE rb_undefine_finalizer(VALUE obj) {
    st_data_t k = (st_data_t)obj;
    if (finalizers) st_delete(finalizers, &k, NULL);
    if (!SPECIAL_CONST_P(obj)) RBASIC(obj)->flags &= ~FL_FINALIZE;
    return obj;
}
void rb_gc_copy_finalizer(VALUE dest, VALUE obj) {
    st_data_t a;
    if (!finalizers || SPECIAL_CONST_P(obj) || !(RBASIC(obj)->flags & FL_FINALIZE)) return;
    if (st_lookup(finalizers, (st_data_t)obj, &a)) {
        st_insert(finalizers, (st_data_t)dest, (st_data_t)rb_ary_dup((VALUE)a));
        RBASIC(dest)->flags |= FL_FINALIZE;
    }
}
static VALUE call_final(VALUE a) {
    VALUE *p = (VALUE *)a;
    return rb_funcall(p[0], rb13_id_call, 1, p[1]);
}
void rb_gc_finalize_deferred(void) {
    if (during_final || !deferred_final) return;
    during_final = 1;
    VALUE list = deferred_final;
    deferred_final = 0;
    for (long i = 0; i < RARRAY_LEN(list); i++) {
        VALUE pair = RARRAY_AREF(list, i), id = RARRAY_AREF(pair, 0), procs = RARRAY_AREF(pair, 1);
        for (long j = 0; j < RARRAY_LEN(procs); j++) {
            int st = 0;
            VALUE args[2] = {RARRAY_AREF(procs, j), id};
            rb_protect(call_final, (VALUE)args, &st);
            if (st) rb_set_errinfo(Qnil);
        }
    }
    during_final = 0;
}
static int final_all_i(st_data_t k, st_data_t v, st_data_t a) {
    (void)a;
    if (!deferred_final) deferred_final = rb_ary_new();
    rb_ary_push(deferred_final, rb_assoc_new(rb_obj_id((VALUE)k), (VALUE)v));
    return ST_DELETE;
}
void rb_gc_call_finalizer_at_exit(void) {
    if (finalizers) st_foreach(finalizers, (int (*)())final_all_i, 0);
    rb_gc_finalize_deferred();
}

/* ------------------------------------------------------------------ estatísticas */
static VALUE stat_val(const char *k) {
    if (!strcmp(k, "count")) return LONG2NUM(gc_count);
    if (!strcmp(k, "heap_allocated_pages")) return LONG2NUM(npages);
    if (!strcmp(k, "heap_live_slots")) return LONG2NUM(live_slots);
    if (!strcmp(k, "heap_free_slots")) return LONG2NUM(npages * PAGE_SLOTS - live_slots);
    if (!strcmp(k, "heap_available_slots")) return LONG2NUM(npages * PAGE_SLOTS);
    if (!strcmp(k, "total_allocated_objects")) return LONG2NUM(total_alloc);
    if (!strcmp(k, "total_freed_objects")) return LONG2NUM(total_freed);
    if (!strcmp(k, "malloc_increase_bytes")) return LONG2NUM(malloc_increase);
    if (!strcmp(k, "malloc_increase_bytes_limit")) return LONG2NUM(malloc_limit);
    if (!strcmp(k, "minor_gc_count")) return LONG2NUM(minor_count);
    if (!strcmp(k, "major_gc_count")) return LONG2NUM(gc_count);
    if (!strcmp(k, "total_allocated_pages")) return LONG2NUM(npages);
    if (!strcmp(k, "total_freed_pages")) return INT2FIX(0);
    return Qundef;
}
static const char *stat_keys[] = {"count", "heap_allocated_pages", "heap_live_slots", "heap_free_slots",
                                  "heap_available_slots", "total_allocated_pages", "total_freed_pages",
                                  "total_allocated_objects", "total_freed_objects", "malloc_increase_bytes",
                                  "malloc_increase_bytes_limit", "minor_gc_count", "major_gc_count"};
size_t rb_gc_stat(VALUE key) {
    if (SYMBOL_P(key)) {
        VALUE v = stat_val(rb_id2name(rb_sym2id(key)));
        if (v == Qundef) rb_raise(rb_eArgError, "unknown key: %s", rb_id2name(rb_sym2id(key)));
        return (size_t)NUM2LONG(v);
    }
    if (HASH_P(key)) {
        for (size_t i = 0; i < sizeof stat_keys / sizeof *stat_keys; i++)
            rb_hash_aset(key, rb_id2sym(rb_intern(stat_keys[i])), stat_val(stat_keys[i]));
        return 0;
    }
    rb_raise(rb_eTypeError, "non-hash or symbol given");
}
VALUE rb_gc_latest_gc_info(VALUE key) {
    VALUE h = Qnil;
    const char *ks[] = {"major_by", "gc_by", "immediate_sweep", "have_finalizer", "state"};
    VALUE vs[5] = {Qnil, latest_gc_by ? latest_gc_by : Qnil, Qtrue, RB_BOOL(finalizers && finalizers->num_entries),
                   rb_id2sym(rb_intern("none"))};
    if (gc_count) vs[0] = rb_id2sym(rb_intern("force"));
    if (SYMBOL_P(key)) {
        const char *k = rb_id2name(rb_sym2id(key));
        for (int i = 0; i < 5; i++) if (!strcmp(k, ks[i])) return vs[i];
        rb_raise(rb_eArgError, "unknown key: %s", k);
    }
    h = HASH_P(key) ? key : rb_hash_new();
    for (int i = 0; i < 5; i++) rb_hash_aset(h, rb_id2sym(rb_intern(ks[i])), vs[i]);
    return h;
}
long rb13_gc_live(void) { return live_slots; }
/* ObjectSpace.each_object: percorre os slots vivos */
long rb13_each_object(int (*fn)(VALUE, void *), void *arg) {
    long n = 0;
    for (long p = 0; p < npages; p++) {
        char *b = pages[p].base;
        for (long s = 0; s < PAGE_SLOTS; s++) {
            VALUE v = (VALUE)(b + s * SLOT);
            int t = (int)(RBASIC(v)->flags & T_MASK);
            if (t == T_NONE || t == T_IMEMO || t == T_ICLASS || !RBASIC(v)->klass) continue;
            if (t == T_CLASS && (RBASIC(v)->flags & FL_SINGLETON)) continue;
            n++;
            if (fn(v, arg)) return n;
        }
    }
    return n;
}

/* ------------------------------------------------------------------ pilha */
/* RUBY_INIT_STACK vem antes do ruby_setup: a base fica guardada até a VM subir */
static void *pending_stack_base;
void *rb13_gc_pending_stack_base(void) { return pending_stack_base; }
void ruby_init_stack(volatile VALUE *addr) {
    rb13_gc_set_stack_base((void *)addr);
}
void rb13_gc_set_stack_base(void *base) {
    if (!rb13_th) {
        if (!pending_stack_base || (char *)base > (char *)pending_stack_base) pending_stack_base = base;
        return;
    }
    if (!rb13_th->stack_base || (char *)base > (char *)rb13_th->stack_base) rb13_th->stack_base = base;
}
size_t ruby_stack_length(VALUE **p) {
    volatile VALUE here = 0;
    if (p) *p = (VALUE *)&here;
    if (!rb13_th || !rb13_th->stack_base) return 0;
    return (size_t)(((char *)rb13_th->stack_base - (char *)&here) / (long)sizeof(VALUE));
}
int ruby_stack_check(void) {
    /* 8 MiB na thread principal, o tamanho pedido ao pthread nas outras e nas fibras: avisa com folga de 64 KiB */
    size_t lim = (rb13_th->stack_size ? rb13_th->stack_size : (size_t)8 << 20) - (64u << 10);
    return ruby_stack_length(NULL) * sizeof(VALUE) > lim;
}
