/*
 * mOS libSystem — Ruby.framework (onda 13): concorrência e ganchos. Thread (pthreads com o GVL, fatias de tempo,
 * interrupções, raise/kill/wakeup, locais de thread e de fibra), Mutex, Queue, SizedQueue, ConditionVariable, Fiber
 * (uma pthread por fibra, com o GVL entregue de uma para a outra), Kernel#sleep, Signal e trap, os ganchos de evento
 * (rb_add_event_hook e família), TracePoint, rb_tracearg_*, o inspetor de depuração, rb_profile_frames e os jobs
 * adiados. Código original do mOS.
 */
#include "ruby_onda13_node.h"

VALUE rb_cThread, rb13_cFiber, rb13_cMutex, rb13_cQueue, rb13_cCondVar;
static VALUE cSizedQueue, cTracePoint, cThreadGroup, thgroup_default;
volatile int rb13_sig_pending;
static volatile int pjob_pending;
static int live_threads = 1;
static int global_abort_on_exc, global_report_on_exc = 1;
static rb13_mutex_t thr_m;
static int thr_inited;
static long long slice_start;

int rb_scan_args(int argc, const VALUE *argv, const char *fmt, ...);
void rb_exit(int status) __attribute__((noreturn));
ID rb_intern_str(VALUE s);
VALUE rb13_backtrace_ary(int skip);
VALUE rb13_locations_from_backtrace(VALUE strs);
typedef struct { long sig; char opaque[56]; } rb13_pattr_t;
int pthread_attr_init(rb13_pattr_t *a);
int pthread_attr_setstacksize(rb13_pattr_t *a, size_t n);
int pthread_attr_destroy(rb13_pattr_t *a);
void pthread_exit(void *r) __attribute__((noreturn));
int sched_yield(void);
typedef void (*rb13_sighandler_t)(int);
rb13_sighandler_t signal(int sig, rb13_sighandler_t h);
int raise(int sig);
#define RB13_SIG_DFL ((rb13_sighandler_t)0)
#define RB13_SIG_IGN ((rb13_sighandler_t)1)
#define RB13_SIG_ERR ((rb13_sighandler_t)-1)

#define THREAD_STACK ((size_t)4 << 20)
#define FIBER_STACK ((size_t)1 << 20)

static long long now_ns(void) {
    struct rb13_timespec ts;
    clock_gettime(6, &ts);
    return (long long)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}
static void thr_init_locks(void) {
    if (thr_inited) return;
    pthread_mutex_init(&thr_m, NULL);
    thr_inited = 1;
}
/* acorda todas as threads paradas em wait_for (o predicado de cada uma decide se segue) */
static void notify_all(void) {
    pthread_mutex_lock(&thr_m);
    for (rb13_thread_t *t = rb13_threads; t; t = t->next) pthread_cond_broadcast(&t->cond);
    pthread_mutex_unlock(&thr_m);
}
static void notify_one(rb13_thread_t *t) {
    pthread_mutex_lock(&thr_m);
    pthread_cond_broadcast(&t->cond);
    pthread_mutex_unlock(&thr_m);
}

/* ------------------------------------------------------------------ dados de thread e de fibra */
typedef struct fiberdata fiberdata;
typedef struct {
    rb13_thread_t *t;
    VALUE vars;              /* thread_variable_get/set */
    int priority;
    rb13_thread_t *active;   /* a fibra que roda agora nesta thread */
    VALUE (*cfunc)(void *);  /* rb_thread_create */
    void *carg;
    int is_main;
} thdata;
static void thdata_mark(void *p) {
    thdata *d = p;
    rb_gc_mark(d->vars);
    if (d->t) rb13_gc_mark_thread(d->t);
}
static void thdata_free(void *p) {
    thdata *d = p;
    if (d->t && !d->is_main && d->t->status == 2) {
        if (d->t->locals) st_free_table(d->t->locals);
        if (d->t->fiber) free(d->t->fiber);
        free(d->t);
    }
    ruby_xfree(d);
}
static size_t thdata_size(const void *p) { (void)p; return sizeof(thdata) + sizeof(rb13_thread_t); }
static const rb_data_type_t thread_type = {"thread", {thdata_mark, thdata_free, thdata_size, {0, 0}}, NULL, NULL, 0};
static rb13_thread_t *root_of(rb13_thread_t *t) {
    while (t && t->parent) t = t->parent;
    return t;
}
static thdata *thdata_of(VALUE th) { return rb_check_typeddata(th, &thread_type); }
static rb13_thread_t *th_of(VALUE th) { return thdata_of(th)->t; }
static rb13_thread_t *active_of(rb13_thread_t *root) {
    if (!root || NIL_P(root->self) || !root->self) return root;
    thdata *d = DATA_PTR(root->self);
    return d && d->active ? d->active : root;
}

struct fiberdata {
    rb13_thread_t t;          /* a pthread desta fibra (não usada na fibra raiz) */
    rb13_thread_t *th;        /* quem roda: &t, ou a thread dona na fibra raiz */
    rb13_thread_t *owner;     /* thread (raiz) dona */
    VALUE self, proc, fobj;
    rb_block_call_func *func;
    int state;                /* 0 criada, 1 rodando, 2 suspensa, 3 terminada */
    int is_root, transferred, orphan;
    struct fiberdata *prev;   /* quem chamou resume */
    VALUE xfer;
    int xfer_kind;            /* 0 valor, 1 exceção, 2 morte da thread */
    volatile int go;          /* 1 = sua vez, 2 = o objeto morreu: encerra */
};
enum { FIB_CREATED, FIB_RESUMED, FIB_SUSPENDED, FIB_TERMINATED };

/* ------------------------------------------------------------------ interrupções */
static void run_traps(void);
static void run_postponed_jobs(void);
static void handle_interrupt(rb13_thread_t *t) {
    int k = t->interrupt;
    t->interrupt = 0;
    if (k == 1) {
        VALUE exc = t->pending_exc;
        t->pending_exc = Qnil;
        if (!NIL_P(exc)) rb_exc_raise(exc);
    } else if (k == 2) {
        rb13_thread_t *r = root_of(t);
        r->status = 3;
        rb13_jump(TAG_FATAL, Qnil, Qnil);
    }
}
void rb13_check_ints(void) {
    rb13_thread_t *t = rb13_th;
    if (!t) return;
    if (pjob_pending) run_postponed_jobs();
    if (rb13_sig_pending && root_of(t) == rb13_main_th && !t->trace_running) run_traps();
    if (t->interrupt) handle_interrupt(t);
    if (live_threads > 1 && ((++t->ints_tick) & 255) == 0) {
        long long n = now_ns();
        if (n - slice_start >= 50000000LL && rb13_gvl_waiters() > 0) {
            rb13_gvl_yield();
            slice_start = now_ns();
            if (rb13_th->interrupt) handle_interrupt(rb13_th);
        } else if (n - slice_start >= 50000000LL) slice_start = n;
    }
}
void rb_thread_check_ints(void) { rb13_check_ints(); }
int rb_thread_interrupted(VALUE th) {
    rb13_thread_t *t = active_of(th_of(th));
    return t->interrupt != 0;
}

/* espera até pred(arg), com prazo em segundos (< 0 = sem prazo); devolve 1 se pred, 0 se o prazo venceu */
static int wait_for(int (*pred)(void *), void *arg, double timeout) {
    rb13_thread_t *me = rb13_th;
    long long deadline = timeout < 0 ? -1 : now_ns() + (long long)(timeout * 1e9);
    for (;;) {
        if (pred(arg)) return 1;
        rb13_check_ints();
        if (pred(arg)) return 1;
        long long n = now_ns();
        if (deadline >= 0 && n >= deadline) return 0;
        long long slice = 100000000LL;
        if (deadline >= 0 && deadline - n < slice) slice = deadline - n;
        int old = me->status;
        me->status = 1;
        rb13_gvl_release();
        pthread_mutex_lock(&thr_m);
        if (!me->interrupt && !rb13_sig_pending) {
            struct rb13_timespec rt;
            clock_gettime(0, &rt);
            long long abs = (long long)rt.tv_sec * 1000000000LL + rt.tv_nsec + slice;
            rt.tv_sec = (long)(abs / 1000000000LL);
            rt.tv_nsec = (long)(abs % 1000000000LL);
            pthread_cond_timedwait(&me->cond, &thr_m, &rt);
        }
        pthread_mutex_unlock(&thr_m);
        rb13_gvl_acquire_as(me);
        me->status = old == 1 ? 0 : old;
    }
}
static int pred_wakeup(void *a) {
    rb13_thread_t *t = a;
    if (t->wakeup) { t->wakeup = 0; return 1; }
    return 0;
}

/* ------------------------------------------------------------------ sleep */
static double interval_of(VALUE v) {
    if (NIL_P(v) || !(FIXNUM_P(v) || FLONUM_P(v) || TYPE_P(v, T_FLOAT) || TYPE_P(v, T_BIGNUM) || TYPE_P(v, T_RATIONAL)))
        rb_raise(rb_eTypeError, "can't convert %s into time interval", rb_obj_classname(v));
    double d = NUM2DBL(v);
    if (d < 0) rb_raise(rb_eArgError, "time interval must not be negative");
    return d;
}
static double do_sleep(double secs) {
    rb13_thread_t *me = rb13_th;
    long long t0 = now_ns();
    me->wakeup = 0;
    if (secs < 0) wait_for(pred_wakeup, me, -1);
    else wait_for(pred_wakeup, me, secs);
    return (double)(now_ns() - t0) / 1e9;
}
static VALUE f_sleep(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 0, 1);
    double el = do_sleep(argc ? interval_of(argv[0]) : -1);
    return LONG2NUM((long)(el + 0.5));
}
void rb_thread_wait_for(struct rb13_timeval tv) { do_sleep((double)tv.tv_sec + (double)tv.tv_usec / 1e6); }
void rb_thread_sleep(int sec) { do_sleep((double)sec); }
void rb_thread_sleep_forever(void) { do_sleep(-1); }
void rb_thread_sleep_deadly(void) { do_sleep(-1); }
void rb_thread_schedule(void) {
    rb13_check_ints();
    if (rb13_gvl_waiters() > 0) rb13_gvl_yield();
    else {
        rb13_gvl_release();
        sched_yield();
        rb13_gvl_acquire();
    }
    slice_start = now_ns();
}

/* ------------------------------------------------------------------ Thread */
static VALUE thread_wrap(rb13_thread_t *t, int is_main) {
    thdata *d = ruby_xcalloc(1, sizeof *d);
    d->t = t;
    d->vars = Qnil;
    d->is_main = is_main;
    VALUE obj = rb_data_typed_object_wrap(rb_cThread, d, &thread_type);
    t->self = obj;
    return obj;
}
static rb13_thread_t *new_thread_struct(void) {
    rb13_thread_t *t = calloc(1, sizeof *t);
    t->errinfo = t->value = t->exc = t->proc = t->args = t->pending_exc = t->name = Qnil;
    t->group = thgroup_default ? thgroup_default : Qnil;
    t->pend_val = t->pend_target = Qnil;
    t->report_on_exc = global_report_on_exc;
    t->abort_on_exc = 0;
    pthread_cond_init(&t->cond, NULL);
    return t;
}
static void exec_hooks_simple(uint32_t ev, VALUE self) {
    if (rb13_event_mask & ev) rb13_exec_event_hooks(ev, self, 0, 0, Qnil);
}
static VALUE thread_body(VALUE arg) {
    rb13_thread_t *t = (rb13_thread_t *)arg;
    thdata *d = DATA_PTR(t->self);
    if (d->cfunc) return d->cfunc(d->carg);
    return rb_proc_call(t->proc, t->args);
}
static VALUE thread_inspect(VALUE th);
static void report_exception(rb13_thread_t *t, VALUE exc) {
    VALUE head = thread_inspect(t->self);
    rb_str_cat_cstr(head, " terminated with exception (report_on_exception is true):\n");
    rb13_io_write_fd(2, RSTRING_PTR(head), RSTRING_LEN(head));
    rb13_error_print(exc);
}
static void interrupt_raise(rb13_thread_t *root, VALUE exc) {
    rb13_thread_t *a = active_of(root);
    a->pending_exc = exc;
    a->interrupt = 1;
    notify_one(a);
}
static void *thread_main(void *arg) {
    rb13_thread_t *t = arg;
    t->stack_base = __builtin_frame_address(0);
    rb13_gvl_acquire_as(t);
    slice_start = now_ns();
    exec_hooks_simple(0x400, t->self);
    int state = 0;
    VALUE r = rb_protect(thread_body, (VALUE)t, &state);
    if (state == 0) t->value = r;
    else if (state == TAG_FATAL && t->status == 3) t->value = Qnil;
    else if (state == TAG_RAISE) {
        VALUE exc = t->errinfo;
        t->exc = exc;
        if (RTEST(rb_obj_is_kind_of(exc, rb_eSystemExit))) interrupt_raise(rb13_main_th, exc);
        else {
            if (t->report_on_exc) report_exception(t, exc);
            if (t->abort_on_exc || global_abort_on_exc) interrupt_raise(rb13_main_th, exc);
        }
    } else t->value = t->pend_val;
    exec_hooks_simple(0x800, t->self);
    t->status = 2;
    live_threads--;
    rb13_thread_unregister(t);
    t->cfp = NULL;
    t->tag = NULL;
    notify_all();
    rb13_gvl_release();
    return NULL;
}
static VALUE thread_start(VALUE th, VALUE proc, VALUE args) {
    thdata *d = thdata_of(th);
    rb13_thread_t *t = new_thread_struct();
    d->t = t;
    t->self = th;
    t->proc = proc;
    t->args = args;
    t->stack_size = THREAD_STACK;
    t->safe_level = rb13_th->safe_level;
    rb13_thread_t *cur = root_of(rb13_th);
    t->group = cur->group;
    t->abort_on_exc = 0;
    rb13_thread_register(t);
    live_threads++;
    rb13_pattr_t at;
    pthread_attr_init(&at);
    pthread_attr_setstacksize(&at, THREAD_STACK);
    int e = pthread_create(&t->pth, &at, thread_main, t);
    pthread_attr_destroy(&at);
    if (e) {
        rb13_thread_unregister(t);
        live_threads--;
        t->status = 2;
        rb_raise(rb_eThreadError, "can't create Thread: %s", strerror(e));
    }
    pthread_detach(t->pth);
    return th;
}
static VALUE thread_alloc(VALUE klass) {
    thdata *d = ruby_xcalloc(1, sizeof *d);
    d->vars = Qnil;
    return rb_data_typed_object_wrap(klass, d, &thread_type);
}
static VALUE thread_s_new(int argc, const VALUE *argv, VALUE klass) {
    VALUE th = rb_obj_alloc(klass);
    rb_obj_call_init(th, argc, argv);
    if (!thdata_of(th)->t) rb_raise(rb_eThreadError, "uninitialized thread - check `%s#initialize'", rb_class2name(klass));
    return th;
}
static VALUE thread_initialize(int argc, const VALUE *argv, VALUE th) {
    if (!rb_block_given_p()) rb_raise(rb_eThreadError, "must be called with a block");
    if (thdata_of(th)->t) rb_raise(rb_eThreadError, "already initialized thread");
    return thread_start(th, rb_block_proc(), rb_ary_new_from_values(argc, argv));
}
static VALUE thread_s_start(int argc, const VALUE *argv, VALUE klass) {
    if (!rb_block_given_p()) rb_raise(rb_eThreadError, "must be called with a block");
    VALUE th = rb_obj_alloc(klass);
    return thread_start(th, rb_block_proc(), rb_ary_new_from_values(argc, argv));
}
VALUE rb_thread_create(VALUE (*fn)(void *), void *arg) {
    VALUE th = rb_obj_alloc(rb_cThread);
    thdata *d = thdata_of(th);
    d->cfunc = fn;
    d->carg = arg;
    return thread_start(th, Qnil, rb_ary_new());
}
VALUE rb_thread_current(void) { return root_of(rb13_th)->self; }
VALUE rb_thread_main(void) { return rb13_main_th->self; }
static VALUE thread_s_current(VALUE k) { (void)k; return rb_thread_current(); }
static VALUE thread_s_main(VALUE k) { (void)k; return rb_thread_main(); }
static VALUE thread_s_list(VALUE k) {
    (void)k;
    VALUE a = rb_ary_new();
    for (rb13_thread_t *t = rb13_threads; t; t = t->next)
        if (!t->parent && t->status != 2 && t->self && !NIL_P(t->self)) rb_ary_unshift(a, t->self);
    return a;
}
int rb_thread_alone(void) { return live_threads <= 1; }
static VALUE thread_s_pass(VALUE k) { (void)k; rb_thread_schedule(); return Qnil; }

typedef struct { rb13_thread_t *t; } joinarg;
static int pred_dead(void *a) { return ((joinarg *)a)->t->status == 2; }
static VALUE thread_join_impl(VALUE th, double limit) {
    rb13_thread_t *t = th_of(th);
    if (!t) rb_raise(rb_eThreadError, "uninitialized thread");
    if (t == root_of(rb13_th)) rb_raise(rb_eThreadError, "Target thread must not be current thread");
    if (t == rb13_main_th) rb_raise(rb_eThreadError, "Target thread must not be main thread");
    joinarg ja = {t};
    if (!wait_for(pred_dead, &ja, limit)) return Qnil;
    if (!NIL_P(t->exc) && t->exc) {
        VALUE e = t->exc;
        if (!RTEST(rb_obj_is_kind_of(e, rb_eSystemExit))) rb_exc_raise(e);
    }
    return th;
}
static VALUE thread_join(int argc, const VALUE *argv, VALUE th) {
    rb13_check_arity(argc, 0, 1);
    double lim = -1;
    if (argc && !NIL_P(argv[0])) {
        lim = NUM2DBL(argv[0]);
        if (lim < 0) lim = 0;
    }
    return thread_join_impl(th, lim);
}
static VALUE thread_value(VALUE th) {
    thread_join_impl(th, -1);
    return th_of(th)->value;
}
static VALUE thread_alive_p(VALUE th) { rb13_thread_t *t = th_of(th); return RB_BOOL(t && t->status != 2); }
static VALUE thread_stop_p(VALUE th) {
    rb13_thread_t *t = th_of(th);
    if (!t || t->status == 2) return Qtrue;
    return RB_BOOL(active_of(t)->status == 1);
}
static VALUE thread_status(VALUE th) {
    rb13_thread_t *t = th_of(th);
    if (!t) return Qfalse;
    if (t->status == 2) return NIL_P(t->exc) || !t->exc || RTEST(rb_obj_is_kind_of(t->exc, rb_eSystemExit)) ? Qfalse : Qnil;
    if (t->status == 3) return rb_str_new_cstr("aborting");
    return rb_str_new_cstr(active_of(t)->status == 1 ? "sleep" : "run");
}
VALUE rb_thread_kill(VALUE th) {
    rb13_thread_t *t = th_of(th);
    if (!t || t->status == 2) return th;
    if (t == rb13_main_th) {
        if (root_of(rb13_th) == rb13_main_th) rb_exit(0);
        VALUE a[2] = {INT2FIX(0), rb_str_new_cstr("exit")};
        interrupt_raise(rb13_main_th, rb_class_new_instance(2, a, rb_eSystemExit));
        return th;
    }
    if (t == root_of(rb13_th)) {
        t->status = 3;
        rb13_jump(TAG_FATAL, Qnil, Qnil);
    }
    rb13_thread_t *a = active_of(t);
    a->interrupt = 2;
    notify_one(a);
    return th;
}
static VALUE thread_s_kill(VALUE k, VALUE th) { (void)k; return rb_thread_kill(th); }
static VALUE thread_s_exit(VALUE k) { (void)k; return rb_thread_kill(rb_thread_current()); }
static VALUE thread_raise(int argc, const VALUE *argv, VALUE th) {
    rb13_thread_t *t = th_of(th);
    if (!t || t->status == 2) return Qnil;
    VALUE exc;
    if (argc == 0) exc = rb_exc_new_cstr(rb_eRuntimeError, "unhandled exception");
    else if (argc == 1 && STRING_P(argv[0])) exc = rb_exc_new_str(rb_eRuntimeError, argv[0]);
    else {
        VALUE k = argv[0];
        VALUE m = argc > 1 ? argv[1] : Qundef;
        exc = m == Qundef ? rb_funcall(k, rb_intern("exception"), 0) : rb_funcall(k, rb_intern("exception"), 1, m);
        if (!RTEST(rb_obj_is_kind_of(exc, rb_eException))) rb_raise(rb_eTypeError, "exception class/object expected");
        if (argc > 2) rb_funcall(exc, rb_intern("set_backtrace"), 1, argv[2]);
    }
    if (t == root_of(rb13_th)) rb_exc_raise(exc);
    interrupt_raise(t, exc);
    return Qnil;
}
VALUE rb_thread_wakeup_alive(VALUE th) {
    rb13_thread_t *t = th_of(th);
    if (!t || t->status == 2) return Qnil;
    rb13_thread_t *a = active_of(t);
    a->wakeup = 1;
    notify_one(a);
    return th;
}
VALUE rb_thread_wakeup(VALUE th) {
    if (NIL_P(rb_thread_wakeup_alive(th))) rb_raise(rb_eThreadError, "killed thread");
    return th;
}
VALUE rb_thread_run(VALUE th) {
    rb_thread_wakeup(th);
    rb_thread_schedule();
    return th;
}
VALUE rb_thread_stop(void) {
    if (rb_thread_alone()) rb_raise(rb_eThreadError, "stopping only thread\n\tnote: use sleep to stop forever");
    rb_thread_sleep_deadly();
    return Qnil;
}
static VALUE thread_s_stop(VALUE k) { (void)k; return rb_thread_stop(); }
/* Thread#[] é local da fibra corrente daquela thread */
static st_table *locals_of(rb13_thread_t *t, int create) {
    if (!t->locals && create) t->locals = st_init_numtable();
    return t->locals;
}
VALUE rb_thread_local_aref(VALUE th, ID id) {
    rb13_thread_t *t = th_of(th);
    if (t == root_of(rb13_th)) t = rb13_th;
    st_table *l = locals_of(t, 0);
    st_data_t v;
    if (l && st_lookup(l, (st_data_t)id, &v)) return (VALUE)v;
    return Qnil;
}
VALUE rb_thread_local_aset(VALUE th, ID id, VALUE val) {
    rb13_thread_t *t = th_of(th);
    if (OBJ_FROZEN(th)) rb_error_frozen("thread locals");
    if (t == root_of(rb13_th)) t = rb13_th;
    if (NIL_P(val)) {
        st_table *l = locals_of(t, 0);
        if (l) { st_data_t k = (st_data_t)id; st_delete(l, &k, NULL); }
        return Qnil;
    }
    st_insert(locals_of(t, 1), (st_data_t)id, (st_data_t)val);
    return val;
}
static ID key_id(VALUE k) {
    if (SYMBOL_P(k)) return rb_sym2id(k);
    if (STRING_P(k)) return rb_intern_str(k);
    rb_raise(rb_eTypeError, "%s is not a symbol nor a string", RSTRING_PTR(rb_inspect(k)));
}
static VALUE thread_aref(VALUE th, VALUE k) { return rb_thread_local_aref(th, key_id(k)); }
static VALUE thread_aset(VALUE th, VALUE k, VALUE v) { return rb_thread_local_aset(th, key_id(k), v); }
static VALUE thread_fetch(int argc, const VALUE *argv, VALUE th) {
    rb13_check_arity(argc, 1, 2);
    ID id = key_id(argv[0]);
    rb13_thread_t *t = th_of(th);
    if (t == root_of(rb13_th)) t = rb13_th;
    st_data_t v;
    if (t->locals && st_lookup(t->locals, (st_data_t)id, &v)) return (VALUE)v;
    if (rb_block_given_p()) return rb_yield(argv[0]);
    if (argc == 2) return argv[1];
    rb_raise(rb_eKeyError, "key not found: %s", RSTRING_PTR(rb_inspect(argv[0])));
}
static VALUE thread_key_p(VALUE th, VALUE k) {
    rb13_thread_t *t = th_of(th);
    if (t == root_of(rb13_th)) t = rb13_th;
    return RB_BOOL(t->locals && st_lookup(t->locals, (st_data_t)key_id(k), NULL));
}
static int keys_i(st_data_t k, st_data_t v, st_data_t a) { (void)v; rb_ary_push((VALUE)a, ID2SYM((ID)k)); return ST_CONTINUE; }
static VALUE thread_keys(VALUE th) {
    rb13_thread_t *t = th_of(th);
    if (t == root_of(rb13_th)) t = rb13_th;
    VALUE a = rb_ary_new();
    if (t->locals) st_foreach(t->locals, keys_i, a);
    return a;
}
static VALUE thread_var_get(VALUE th, VALUE k) {
    thdata *d = thdata_of(th);
    if (NIL_P(d->vars)) return Qnil;
    return rb_hash_lookup2(d->vars, ID2SYM(key_id(k)), Qnil);
}
static VALUE thread_var_set(VALUE th, VALUE k, VALUE v) {
    thdata *d = thdata_of(th);
    if (OBJ_FROZEN(th)) rb_error_frozen("thread locals");
    if (NIL_P(d->vars)) d->vars = rb_hash_new();
    rb_hash_aset(d->vars, ID2SYM(key_id(k)), v);
    return v;
}
static VALUE thread_var_p(VALUE th, VALUE k) {
    thdata *d = thdata_of(th);
    if (NIL_P(d->vars)) return Qfalse;
    return RB_BOOL(rb_hash_lookup2(d->vars, ID2SYM(key_id(k)), Qundef) != Qundef);
}
static VALUE thread_vars(VALUE th) {
    thdata *d = thdata_of(th);
    return NIL_P(d->vars) ? rb_ary_new() : rb_funcall(d->vars, rb_intern("keys"), 0);
}
static VALUE thread_name(VALUE th) { rb13_thread_t *t = th_of(th); return t ? t->name : Qnil; }
static VALUE thread_set_name(VALUE th, VALUE n) {
    rb13_thread_t *t = th_of(th);
    if (!NIL_P(n)) n = rb_str_new_frozen(rb_String(n));
    t->name = n;
    return n;
}
static VALUE thread_inspect(VALUE th) {
    rb13_thread_t *t = th_of(th);
    VALUE s = rb_sprintf("#<%s:%p", rb_obj_classname(th), (void *)th);
    if (t && !NIL_P(t->name)) { rb_str_cat_cstr(s, "@"); rb_str_append(s, t->name); }
    if (t && !NIL_P(t->proc) && t->proc) {
        VALUE loc = rb_funcall(t->proc, rb_intern("source_location"), 0);
        if (!NIL_P(loc)) rb_str_catf(s, " %s:%ld", RSTRING_PTR(RARRAY_AREF(loc, 0)), FIX2LONG(RARRAY_AREF(loc, 1)));
    }
    VALUE st = thread_status(th);
    rb_str_cat_cstr(s, " ");
    rb_str_append(s, STRING_P(st) ? st : rb_str_new_cstr("dead"));
    rb_str_cat_cstr(s, ">");
    return s;
}
static VALUE thread_abort_get(VALUE th) { return RB_BOOL(th_of(th)->abort_on_exc); }
static VALUE thread_abort_set(VALUE th, VALUE v) { th_of(th)->abort_on_exc = RTEST(v); return v; }
static VALUE thread_report_get(VALUE th) { return RB_BOOL(th_of(th)->report_on_exc); }
static VALUE thread_report_set(VALUE th, VALUE v) { th_of(th)->report_on_exc = RTEST(v); return v; }
static VALUE thread_s_abort_get(VALUE k) { (void)k; return RB_BOOL(global_abort_on_exc); }
static VALUE thread_s_abort_set(VALUE k, VALUE v) { (void)k; global_abort_on_exc = RTEST(v); return v; }
static VALUE thread_s_report_get(VALUE k) { (void)k; return RB_BOOL(global_report_on_exc); }
static VALUE thread_s_report_set(VALUE k, VALUE v) { (void)k; global_report_on_exc = RTEST(v); return v; }
static VALUE thread_priority(VALUE th) { return INT2FIX(thdata_of(th)->priority); }
static VALUE thread_set_priority(VALUE th, VALUE p) {
    int v = NUM2INT(p);
    if (v > 3) v = 3;
    if (v < -3) v = -3;
    thdata_of(th)->priority = v;
    return p;
}
static VALUE thread_group(VALUE th) { rb13_thread_t *t = th_of(th); return t && t->status != 2 ? t->group : Qnil; }
static VALUE thread_safe_level(VALUE th) { return INT2FIX(th_of(th)->safe_level); }
static VALUE thread_backtrace(int argc, const VALUE *argv, VALUE th) {
    rb13_check_arity(argc, 0, 2);
    rb13_thread_t *t = th_of(th);
    if (!t || t->status == 2) return Qnil;
    rb13_thread_t *a = active_of(t);
    rb13_thread_t *saved = rb13_th;
    VALUE bt;
    if (a == saved) bt = rb13_backtrace_ary(1);
    else {
        rb13_th = a;   /* a outra thread está parada fora do GVL: os frames dela não mudam */
        bt = rb13_backtrace_ary(0);
        rb13_th = saved;
    }
    long lev = argc > 0 ? NUM2LONG(argv[0]) : 0;
    long n = argc > 1 ? NUM2LONG(argv[1]) : RARRAY_LEN(bt);
    VALUE r = rb_ary_subseq(bt, lev, n);
    return NIL_P(r) ? rb_ary_new() : r;
}
static VALUE thread_backtrace_locations(int argc, const VALUE *argv, VALUE th) {
    VALUE bt = thread_backtrace(argc, argv, th);
    return NIL_P(bt) ? Qnil : rb13_locations_from_backtrace(bt);
}
static VALUE thread_pending_p(int argc, const VALUE *argv, VALUE th) {
    rb13_check_arity(argc, 0, 1);
    rb13_thread_t *t = active_of(th_of(th));
    if (!t->interrupt) return Qfalse;
    if (argc && !NIL_P(t->pending_exc) && t->interrupt == 1) return rb_obj_is_kind_of(t->pending_exc, argv[0]);
    return Qtrue;
}
static VALUE thread_s_handle_interrupt(VALUE k, VALUE mask) {
    (void)k;
    if (!HASH_P(mask)) rb_raise(rb_eArgError, "unknown mask signature");
    if (!rb_block_given_p()) rb_raise(rb_eArgError, "block is needed.");
    /* as interrupções são entregues nos pontos de checagem; a máscara (:never/:on_blocking) não é aplicada */
    return rb_yield(Qnil);
}
static VALUE thread_s_pending_p(int argc, const VALUE *argv, VALUE k) { (void)k; return thread_pending_p(argc, argv, rb_thread_current()); }
static VALUE thread_eqq(VALUE a, VALUE b) { return RB_BOOL(a == b); }
static VALUE thread_wakeup_m(VALUE th) { return rb_thread_wakeup(th); }
static VALUE thread_run_m(VALUE th) { return rb_thread_run(th); }
static VALUE thread_kill_m(VALUE th) { return rb_thread_kill(th); }
void rb_thread_atfork(void) {
    /* no filho do fork só a thread corrente existe */
    rb13_thread_t *me = rb13_th;
    rb13_thread_t *root = root_of(me);
    rb13_vm_atfork();
    pthread_mutex_init(&thr_m, NULL);
    for (rb13_thread_t *t = rb13_threads; t; t = t->next)
        if (t != me && t != root) t->status = 2;
    rb13_threads = me;
    me->next = NULL;
    if (root != me) { root->next = NULL; }
    rb13_main_th = root;
    if (root->self && !NIL_P(root->self)) ((thdata *)DATA_PTR(root->self))->is_main = 1;
    me->pth = pthread_self();
    live_threads = 1;
}
void rb_thread_atfork_before_exec(void) {
    rb13_thread_t *me = rb13_th;
    rb13_vm_atfork();
    pthread_mutex_init(&thr_m, NULL);
    me->pth = pthread_self();
}

/* ThreadGroup */
static VALUE thgroup_list(VALUE g) {
    VALUE a = rb_ary_new();
    for (rb13_thread_t *t = rb13_threads; t; t = t->next)
        if (!t->parent && t->status != 2 && t->group == g && t->self) rb_ary_push(a, t->self);
    return a;
}
static VALUE thgroup_add(VALUE g, VALUE th) {
    rb13_thread_t *t = th_of(th);
    if (OBJ_FROZEN(g)) rb_raise(rb_eThreadError, "can't move to the frozen thread group");
    if (RTEST(rb_ivar_get(g, rb_intern("@__enclosed")))) rb_raise(rb_eThreadError, "can't move to the enclosed thread group");
    if (!NIL_P(t->group) && t->group && RTEST(rb_ivar_get(t->group, rb_intern("@__enclosed"))))
        rb_raise(rb_eThreadError, "can't move from the enclosed thread group");
    t->group = g;
    return g;
}
static VALUE thgroup_enclose(VALUE g) { rb_ivar_set(g, rb_intern("@__enclosed"), Qtrue); return g; }
static VALUE thgroup_enclosed_p(VALUE g) { return RB_BOOL(RTEST(rb_ivar_get(g, rb_intern("@__enclosed")))); }

/* ------------------------------------------------------------------ Mutex */
typedef struct { VALUE owner; int locked; long waiting; } mutexdata;
static void mutex_mark(void *p) { rb_gc_mark(((mutexdata *)p)->owner); }
static size_t mutex_size(const void *p) { (void)p; return sizeof(mutexdata); }
static const rb_data_type_t mutex_type = {"mutex", {mutex_mark, RUBY_DEFAULT_FREE, mutex_size, {0, 0}}, NULL, NULL, 0};
static VALUE mutex_alloc(VALUE k) {
    mutexdata *m = ruby_xcalloc(1, sizeof *m);
    m->owner = Qnil;
    return rb_data_typed_object_wrap(k, m, &mutex_type);
}
static mutexdata *get_mutex(VALUE v) { return rb_check_typeddata(v, &mutex_type); }
VALUE rb_mutex_new(void) { return mutex_alloc(rb13_cMutex); }
static int owner_dead(mutexdata *m) {
    if (NIL_P(m->owner)) return 1;
    rb13_thread_t *t = th_of(m->owner);
    return !t || t->status == 2;
}
static int pred_unlocked(void *a) {
    mutexdata *m = a;
    return !m->locked || owner_dead(m);
}
VALUE rb_mutex_locked_p(VALUE self) { return RB_BOOL(get_mutex(self)->locked); }
VALUE rb_mutex_trylock(VALUE self) {
    mutexdata *m = get_mutex(self);
    if (m->locked && !owner_dead(m)) return Qfalse;
    m->locked = 1;
    m->owner = rb_thread_current();
    return Qtrue;
}
VALUE rb_mutex_lock(VALUE self) {
    mutexdata *m = get_mutex(self);
    VALUE me = rb_thread_current();
    if (m->locked && m->owner == me) rb_raise(rb_eThreadError, "deadlock; recursive locking");
    if (m->locked && !owner_dead(m)) {
        m->waiting++;
        rb13_tag_t tag;
        RB13_PUSH_TAG(tag);
        int st = RB13_EXEC_TAG(tag);
        if (st == 0) wait_for(pred_unlocked, m, -1);
        RB13_POP_TAG(tag);
        m->waiting--;
        if (st) rb13_jump(st, tag.val, tag.target);
    }
    m->locked = 1;
    m->owner = me;
    return self;
}
VALUE rb_mutex_unlock(VALUE self) {
    mutexdata *m = get_mutex(self);
    if (!m->locked) rb_raise(rb_eThreadError, "Attempt to unlock a mutex which is not locked");
    if (m->owner != rb_thread_current()) rb_raise(rb_eThreadError, "Attempt to unlock a mutex which is locked by another thread");
    m->locked = 0;
    m->owner = Qnil;
    if (m->waiting) notify_all();
    return self;
}
static VALUE mutex_owned_p(VALUE self) {
    mutexdata *m = get_mutex(self);
    return RB_BOOL(m->locked && m->owner == rb_thread_current());
}
VALUE rb_mutex_sleep(VALUE self, VALUE timeout) {
    double t = NIL_P(timeout) ? -1 : interval_of(timeout);
    rb_mutex_unlock(self);
    rb13_tag_t tag;
    volatile double el = 0;
    RB13_PUSH_TAG(tag);
    int st = RB13_EXEC_TAG(tag);
    if (st == 0) el = do_sleep(t);
    RB13_POP_TAG(tag);
    rb_mutex_lock(self);
    if (st) rb13_jump(st, tag.val, tag.target);
    if (t >= 0 && el >= t) return Qnil;
    return LONG2NUM((long)(el + 0.5));
}
static VALUE mutex_sleep_m(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 0, 1);
    VALUE r = rb_mutex_sleep(self, argc ? argv[0] : Qnil);
    if (NIL_P(r) && argc && !NIL_P(argv[0])) return LONG2NUM((long)(interval_of(argv[0]) + 0.5));
    return r;
}
VALUE rb_mutex_synchronize(VALUE mutex, VALUE (*func)(VALUE), VALUE arg) {
    rb_mutex_lock(mutex);
    return rb_ensure(func, arg, rb_mutex_unlock, mutex);
}
static VALUE sync_yield(VALUE a) { (void)a; return rb_yield(Qundef); }
static VALUE mutex_synchronize_m(VALUE self) {
    if (!rb_block_given_p()) rb_raise(rb_eThreadError, "must be called with a block");
    return rb_mutex_synchronize(self, sync_yield, Qnil);
}
static VALUE mutex_lock_m(VALUE self) { return rb_mutex_lock(self); }
static VALUE mutex_unlock_m(VALUE self) { return rb_mutex_unlock(self); }
static VALUE mutex_trylock_m(VALUE self) { return rb_mutex_trylock(self); }
static VALUE mutex_locked_m(VALUE self) { return rb_mutex_locked_p(self); }

/* ------------------------------------------------------------------ ConditionVariable */
typedef struct cvwaiter { rb13_thread_t *t; struct cvwaiter *next; } cvwaiter;
typedef struct { cvwaiter *head; } cvdata;
static size_t cv_size(const void *p) { (void)p; return sizeof(cvdata); }
static const rb_data_type_t cv_type = {"condvar", {NULL, RUBY_DEFAULT_FREE, cv_size, {0, 0}}, NULL, NULL, 0};
static VALUE cv_alloc(VALUE k) { return rb_data_typed_object_wrap(k, ruby_xcalloc(1, sizeof(cvdata)), &cv_type); }
static cvdata *get_cv(VALUE v) { return rb_check_typeddata(v, &cv_type); }
typedef struct { VALUE cv, mutex, timeout; cvwaiter *w; } cvwait;
static VALUE cv_sleep(VALUE a) {
    cvwait *c = (cvwait *)a;
    if (rb_typeddata_is_kind_of(c->mutex, &mutex_type)) return rb_mutex_sleep(c->mutex, c->timeout);
    return rb_funcall(c->mutex, rb_intern("sleep"), 1, c->timeout);
}
static VALUE cv_unlink(VALUE a) {
    cvwait *c = (cvwait *)a;
    cvdata *d = get_cv(c->cv);
    for (cvwaiter **p = &d->head; *p; p = &(*p)->next)
        if (*p == c->w) { *p = c->w->next; break; }
    return Qnil;
}
static VALUE cv_wait(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 1, 2);
    cvdata *d = get_cv(self);
    cvwaiter w = {rb13_th, NULL};
    cvwaiter **p = &d->head;
    while (*p) p = &(*p)->next;
    *p = &w;
    cvwait c = {self, argv[0], argc > 1 ? argv[1] : Qnil, &w};
    rb_ensure(cv_sleep, (VALUE)&c, cv_unlink, (VALUE)&c);
    return self;
}
static VALUE cv_signal(VALUE self) {
    cvdata *d = get_cv(self);
    cvwaiter *w = d->head;
    if (w) {
        d->head = w->next;
        w->next = NULL;
        w->t->wakeup = 1;
        notify_one(w->t);
    }
    return self;
}
static VALUE cv_broadcast(VALUE self) {
    cvdata *d = get_cv(self);
    cvwaiter *w = d->head;
    d->head = NULL;
    while (w) {
        cvwaiter *n = w->next;
        w->next = NULL;
        w->t->wakeup = 1;
        w = n;
    }
    notify_all();
    return self;
}
static VALUE no_marshal(VALUE self) { rb_raise(rb_eTypeError, "can't dump %s", rb_obj_classname(self)); }

/* ------------------------------------------------------------------ Queue / SizedQueue */
typedef struct { VALUE buf; int closed; long max; long num_waiting, push_waiting; } queuedata;
static void queue_mark(void *p) { rb_gc_mark(((queuedata *)p)->buf); }
static size_t queue_size(const void *p) { (void)p; return sizeof(queuedata); }
static const rb_data_type_t queue_type = {"queue", {queue_mark, RUBY_DEFAULT_FREE, queue_size, {0, 0}}, NULL, NULL, 0};
static VALUE queue_alloc(VALUE k) {
    queuedata *q = ruby_xcalloc(1, sizeof *q);
    q->buf = rb_ary_new();
    return rb_data_typed_object_wrap(k, q, &queue_type);
}
static queuedata *get_queue(VALUE v) { return rb_check_typeddata(v, &queue_type); }
static int pred_q_item(void *a) { queuedata *q = a; return RARRAY_LEN(q->buf) > 0 || q->closed; }
static int pred_q_space(void *a) { queuedata *q = a; return RARRAY_LEN(q->buf) < q->max || q->closed; }
typedef struct { queuedata *q; int (*pred)(void *); long *ctr; } qwait;
static VALUE q_wait_body(VALUE a) { qwait *w = (qwait *)a; wait_for(w->pred, w->q, -1); return Qnil; }
static VALUE q_wait_done(VALUE a) { qwait *w = (qwait *)a; (*w->ctr)--; return Qnil; }
static void q_wait(queuedata *q, int (*pred)(void *), long *ctr) {
    qwait w = {q, pred, ctr};
    (*ctr)++;
    rb_ensure(q_wait_body, (VALUE)&w, q_wait_done, (VALUE)&w);
}
static VALUE queue_initialize(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 0, 1);
    queuedata *q = get_queue(self);
    if (argc) {
        VALUE a = rb_check_array_type(argv[0]);
        if (NIL_P(a)) {
            if (!rb_respond_to(argv[0], rb_intern("to_a"))) rb_raise(rb_eTypeError, "can't convert %s into Array", rb_obj_classname(argv[0]));
            a = rb_convert_type(argv[0], T_ARRAY, "Array", "to_a");
        }
        q->buf = rb_ary_dup(a);
    }
    return self;
}
static VALUE queue_push(VALUE self, VALUE v) {
    queuedata *q = get_queue(self);
    if (q->closed) rb_raise(rb13_eClosedQueueError, "queue closed");
    rb_ary_push(q->buf, v);
    if (q->num_waiting) notify_all();
    return self;
}
static VALUE queue_pop(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 0, 1);
    int nb = argc && RTEST(argv[0]);
    queuedata *q = get_queue(self);
    while (RARRAY_LEN(q->buf) == 0) {
        if (nb) rb_raise(rb_eThreadError, "queue empty");
        if (q->closed) return Qnil;
        q_wait(q, pred_q_item, &q->num_waiting);
    }
    VALUE v = rb_ary_shift(q->buf);
    if (q->push_waiting) notify_all();
    return v;
}
static VALUE queue_close(VALUE self) {
    queuedata *q = get_queue(self);
    if (!q->closed) {
        q->closed = 1;
        notify_all();
    }
    return self;
}
static VALUE queue_closed_p(VALUE self) { return RB_BOOL(get_queue(self)->closed); }
static VALUE queue_empty_p(VALUE self) { return RB_BOOL(RARRAY_LEN(get_queue(self)->buf) == 0); }
static VALUE queue_clear(VALUE self) {
    queuedata *q = get_queue(self);
    rb_ary_clear(q->buf);
    if (q->push_waiting) notify_all();
    return self;
}
static VALUE queue_length(VALUE self) { return LONG2NUM(RARRAY_LEN(get_queue(self)->buf)); }
static VALUE queue_num_waiting(VALUE self) {
    queuedata *q = get_queue(self);
    return LONG2NUM(q->num_waiting + q->push_waiting);
}
static VALUE szq_initialize(VALUE self, VALUE max) {
    long m = NUM2LONG(max);
    if (m <= 0) rb_raise(rb_eArgError, "queue size must be positive");
    get_queue(self)->max = m;
    return self;
}
static VALUE szq_max(VALUE self) { return LONG2NUM(get_queue(self)->max); }
static VALUE szq_set_max(VALUE self, VALUE max) {
    long m = NUM2LONG(max);
    if (m <= 0) rb_raise(rb_eArgError, "queue size must be positive");
    queuedata *q = get_queue(self);
    q->max = m;
    if (q->push_waiting) notify_all();
    return max;
}
static VALUE szq_push(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 1, 2);
    int nb = argc > 1 && RTEST(argv[1]);
    queuedata *q = get_queue(self);
    if (q->closed) rb_raise(rb13_eClosedQueueError, "queue closed");
    while (RARRAY_LEN(q->buf) >= q->max) {
        if (nb) rb_raise(rb_eThreadError, "queue full");
        q_wait(q, pred_q_space, &q->push_waiting);
        if (q->closed) rb_raise(rb13_eClosedQueueError, "queue closed");
    }
    rb_ary_push(q->buf, argv[0]);
    if (q->num_waiting) notify_all();
    return self;
}

/* ------------------------------------------------------------------ Fiber */
static void fiber_mark(void *p) {
    fiberdata *f = p;
    rb_gc_mark(f->proc);
    rb_gc_mark(f->fobj);
    rb_gc_mark(f->xfer);
    if (!f->is_root && f->state != FIB_CREATED && f->state != FIB_TERMINATED) rb13_gc_mark_thread(&f->t);
}
static void fiber_free(void *p) {
    fiberdata *f = p;
    if (f->is_root) return;   /* a raiz pertence à thread */
    if (f->state == FIB_SUSPENDED || f->state == FIB_RESUMED) {
        /* fibra abandonada: a pthread dela acorda, vê go = 2 e termina sozinha, liberando a memória */
        rb13_thread_unregister(&f->t);
        pthread_mutex_lock(&thr_m);
        f->go = 2;
        pthread_cond_broadcast(&f->t.cond);
        pthread_mutex_unlock(&thr_m);
        return;
    }
    if (f->t.locals) st_free_table(f->t.locals);
    free(f);
}
static size_t fiber_size(const void *p) { (void)p; return sizeof(fiberdata) + FIBER_STACK; }
static const rb_data_type_t fiber_type = {"fiber", {fiber_mark, fiber_free, fiber_size, {0, 0}}, NULL, NULL, 0};
static fiberdata *root_fiber(rb13_thread_t *root) {
    if (root->fiber) return root->fiber;
    fiberdata *f = calloc(1, sizeof *f);
    f->th = root;
    f->owner = root;
    f->is_root = 1;
    f->state = FIB_RESUMED;
    f->proc = f->fobj = f->xfer = Qnil;
    f->self = rb_data_typed_object_wrap(rb13_cFiber, f, &fiber_type);
    rb_gc_register_mark_object(f->self);
    root->fiber = f;
    return f;
}
static fiberdata *cur_fiber(void) {
    rb13_thread_t *t = rb13_th;
    if (t->fiber) return t->fiber;
    return root_fiber(root_of(t));
}
static VALUE fiber_body(VALUE a) {
    fiberdata *f = (fiberdata *)a;
    VALUE v = f->xfer;
    f->xfer = Qnil;
    if (f->func) {
        int argc = 0;
        const VALUE *argv = NULL;
        VALUE arg0 = Qnil;
        if (TYPE_P(v, T_ARRAY)) { argc = (int)RARRAY_LEN(v); argv = RARRAY_PTR(v); arg0 = argc ? argv[0] : Qnil; }
        return f->func(arg0, f->fobj, argc, argv, Qnil);
    }
    return rb_proc_call(f->proc, TYPE_P(v, T_ARRAY) ? v : rb_ary_new_from_values(1, &v));
}
static void fiber_wait_turn(fiberdata *me) {
    pthread_mutex_lock(&thr_m);
    while (!me->go) pthread_cond_wait(&me->th->cond, &thr_m);
    int g = me->go;
    me->go = 0;
    pthread_mutex_unlock(&thr_m);
    if (g == 2) {
        if (me->t.locals) st_free_table(me->t.locals);
        free(me);
        pthread_exit(NULL);
    }
    rb13_gvl_acquire_as(me->th);
}
static void fiber_give_turn(fiberdata *to) {
    rb13_gvl_handoff(to->th);
    pthread_mutex_lock(&thr_m);
    to->go = 1;
    pthread_cond_broadcast(&to->th->cond);
    pthread_mutex_unlock(&thr_m);
}
static void set_active(fiberdata *f) {
    rb13_thread_t *root = f->owner;
    if (root->self && !NIL_P(root->self)) ((thdata *)DATA_PTR(root->self))->active = f->th;
}
static void *fiber_main(void *arg) {
    fiberdata *f = arg;
    f->t.stack_base = __builtin_frame_address(0);
    rb13_gvl_acquire_as(&f->t);
    int state = 0;
    VALUE r = rb_protect(fiber_body, (VALUE)f, &state);
    fiberdata *to = f->prev ? f->prev : root_fiber(f->owner);
    f->prev = NULL;
    if (state == 0) { to->xfer = r; to->xfer_kind = 0; }
    else if (state == TAG_RAISE) { to->xfer = f->t.errinfo; to->xfer_kind = 1; }
    else if (state == TAG_FATAL) { to->xfer = Qnil; to->xfer_kind = 2; }
    else { to->xfer = f->t.pend_val; to->xfer_kind = 0; }
    f->state = FIB_TERMINATED;
    f->t.status = 2;
    rb13_thread_unregister(&f->t);
    to->state = FIB_RESUMED;
    set_active(to);
    if (rb13_event_mask & 0x1000) rb13_exec_event_hooks(0x1000, to->self, 0, 0, Qnil);
    fiber_give_turn(to);
    return NULL;
}
static VALUE fiber_switch(fiberdata *to, int argc, const VALUE *argv) {
    fiberdata *me = cur_fiber();
    /* a primeira entrada leva os argumentos do bloco; as outras, o valor de volta do yield */
    if (to->state == FIB_CREATED) to->xfer = rb_ary_new_from_values(argc, argv);
    else to->xfer = argc == 0 ? Qnil : argc == 1 ? argv[0] : rb_ary_new_from_values(argc, argv);
    to->xfer_kind = 0;
    int start = to->state == FIB_CREATED;
    me->state = FIB_SUSPENDED;
    to->state = FIB_RESUMED;
    set_active(to);
    if (rb13_event_mask & 0x1000) rb13_exec_event_hooks(0x1000, to->self, 0, 0, Qnil);
    if (start) {
        rb13_thread_register(&to->t);
        rb13_pattr_t at;
        pthread_attr_init(&at);
        pthread_attr_setstacksize(&at, FIBER_STACK);
        rb13_gvl_handoff(&to->t);
        int e = pthread_create(&to->t.pth, &at, fiber_main, to);
        pthread_attr_destroy(&at);
        if (e) {
            rb13_gvl_acquire_as(me->th);
            rb13_thread_unregister(&to->t);
            to->state = FIB_TERMINATED;
            me->state = FIB_RESUMED;
            set_active(me);
            rb_raise(rb13_eFiberError, "can't create fiber: %s", strerror(e));
        }
        pthread_detach(to->t.pth);
    } else fiber_give_turn(to);
    fiber_wait_turn(me);
    me->state = FIB_RESUMED;
    VALUE v = me->xfer;
    int k = me->xfer_kind;
    me->xfer = Qnil;
    me->xfer_kind = 0;
    if (k == 1) rb_exc_raise(v);
    if (k == 2) {
        root_of(rb13_th)->status = 3;
        rb13_jump(TAG_FATAL, Qnil, Qnil);
    }
    return v;
}
static VALUE fiber_alloc(VALUE k) {
    fiberdata *f = calloc(1, sizeof *f);
    f->proc = f->fobj = f->xfer = Qnil;
    f->th = &f->t;
    f->state = FIB_CREATED;
    return rb_data_typed_object_wrap(k, f, &fiber_type);
}
static void fiber_setup(VALUE self) {
    fiberdata *f = DATA_PTR(self);
    rb13_thread_t *owner = root_of(rb13_th);
    f->self = self;
    f->owner = owner;
    rb13_thread_t *t = &f->t;
    t->errinfo = t->value = t->exc = t->proc = t->args = t->pending_exc = t->name = Qnil;
    t->self = Qnil;
    t->group = owner->group;
    t->pend_val = t->pend_target = Qnil;
    t->parent = owner;
    t->fiber = f;
    t->stack_size = FIBER_STACK;
    t->safe_level = owner->safe_level;
    pthread_cond_init(&t->cond, NULL);
}
static VALUE fiber_initialize(VALUE self) {
    if (!rb_block_given_p()) rb_raise(rb_eArgError, "tried to create Proc object without a block");
    fiberdata *f = rb_check_typeddata(self, &fiber_type);
    if (f->owner) rb_raise(rb13_eFiberError, "already initialized fiber");
    fiber_setup(self);
    f->proc = rb_block_proc();
    return self;
}
VALUE rb_fiber_new(rb_block_call_func *func, VALUE obj) {
    VALUE self = fiber_alloc(rb13_cFiber);
    fiber_setup(self);
    fiberdata *f = DATA_PTR(self);
    f->func = func;
    f->fobj = obj;
    return self;
}
static fiberdata *get_fiber(VALUE v) {
    fiberdata *f = rb_check_typeddata(v, &fiber_type);
    if (!f->owner) rb_raise(rb13_eFiberError, "uninitialized fiber");
    return f;
}
VALUE rb_fiber_current(void) { return cur_fiber()->self; }
VALUE rb_fiber_alive_p(VALUE fib) { return RB_BOOL(get_fiber(fib)->state != FIB_TERMINATED); }
VALUE rb_fiber_resume(VALUE fib, int argc, const VALUE *argv) {
    fiberdata *f = get_fiber(fib);
    fiberdata *me = cur_fiber();
    if (f->owner != root_of(rb13_th)) rb_raise(rb13_eFiberError, "fiber called across threads");
    if (f == me) rb_raise(rb13_eFiberError, "attempt to resume the current fiber");
    if (f->state == FIB_TERMINATED) rb_raise(rb13_eFiberError, "dead fiber called");
    if (f->prev || f->is_root || f->state == FIB_RESUMED) rb_raise(rb13_eFiberError, "attempt to resume a resumed fiber (double resume)");
    if (f->transferred) rb_raise(rb13_eFiberError, "cannot resume transferred Fiber");
    f->prev = me;
    return fiber_switch(f, argc, argv);
}
VALUE rb_fiber_yield(int argc, const VALUE *argv) {
    fiberdata *me = cur_fiber();
    if (me->is_root) rb_raise(rb13_eFiberError, "can't yield from root fiber");
    fiberdata *to = me->prev;
    if (!to) rb_raise(rb13_eFiberError, "attempt to yield on a not resumed fiber");
    me->prev = NULL;
    return fiber_switch(to, argc, argv);
}
static VALUE fiber_resume_m(int argc, const VALUE *argv, VALUE self) { return rb_fiber_resume(self, argc, argv); }
static VALUE fiber_s_yield(int argc, const VALUE *argv, VALUE k) { (void)k; return rb_fiber_yield(argc, argv); }
static VALUE fiber_alive_m(VALUE self) { return rb_fiber_alive_p(self); }
static VALUE fiber_s_current(VALUE k) { (void)k; return rb_fiber_current(); }
static VALUE fiber_transfer(int argc, const VALUE *argv, VALUE self) {
    fiberdata *f = get_fiber(self);
    fiberdata *me = cur_fiber();
    if (f->owner != root_of(rb13_th)) rb_raise(rb13_eFiberError, "fiber called across threads");
    if (f == me) return argc == 0 ? Qnil : argc == 1 ? argv[0] : rb_ary_new_from_values(argc, argv);
    if (f->state == FIB_TERMINATED) rb_raise(rb13_eFiberError, "dead fiber called");
    if (f->prev) rb_raise(rb13_eFiberError, "attempt to transfer to a resuming fiber");
    if (!f->is_root) f->transferred = 1;
    return fiber_switch(f, argc, argv);
}
static VALUE fiber_inspect(VALUE self) {
    fiberdata *f = rb_check_typeddata(self, &fiber_type);
    static const char *st[] = {"created", "resumed", "suspended", "terminated"};
    return rb_sprintf("#<%s:%p (%s)>", rb_obj_classname(self), (void *)self, st[f->state & 3]);
}

/* ------------------------------------------------------------------ sinais */
#define NSIG_RB 32
static const struct { const char *name; int no; } signames[] = {
    {"EXIT", 0}, {"HUP", 1}, {"INT", 2}, {"QUIT", 3}, {"ILL", 4}, {"TRAP", 5}, {"ABRT", 6}, {"IOT", 6}, {"EMT", 7},
    {"FPE", 8}, {"KILL", 9}, {"BUS", 10}, {"SEGV", 11}, {"SYS", 12}, {"PIPE", 13}, {"ALRM", 14}, {"TERM", 15},
    {"URG", 16}, {"STOP", 17}, {"TSTP", 18}, {"CONT", 19}, {"CHLD", 20}, {"CLD", 20}, {"TTIN", 21}, {"TTOU", 22},
    {"IO", 23}, {"XCPU", 24}, {"XFSZ", 25}, {"VTALRM", 26}, {"PROF", 27}, {"WINCH", 28}, {"INFO", 29}, {"USR1", 30},
    {"USR2", 31}, {NULL, 0}};
int rb13_signo(const char *name) {
    for (int i = 0; signames[i].name; i++) if (!strcmp(signames[i].name, name)) return signames[i].no;
    return -1;
}
const char *ruby_signal_name(int no) {
    for (int i = 1; signames[i].name; i++) if (signames[i].no == no) return signames[i].name;
    return NULL;
}
static volatile int sig_hits[NSIG_RB];
static VALUE trap_cmd[NSIG_RB];       /* Qnil: o padrão do Ruby; Qtrue: ignorar; Qfalse: o do sistema; "EXIT"; Proc */
static int ruby_handled[NSIG_RB];
static void rb13_sighandler(int sig) {
    if (sig > 0 && sig < NSIG_RB) sig_hits[sig]++;
    rb13_sig_pending = 1;
}
static int ruby_default_sig(int sig) {
    return sig == 1 || sig == 2 || sig == 3 || sig == 14 || sig == 15 || sig == 30 || sig == 31;
}
static VALUE signal_exc(int sig) {
    if (sig == 2) {
        VALUE a[1] = {rb_str_new_cstr("")};
        return rb_class_new_instance(1, a, rb_eInterrupt);
    }
    VALUE a[1] = {INT2FIX(sig)};
    return rb_class_new_instance(1, a, rb_eSignal);
}
static void deliver(int sig) {
    VALUE cmd = trap_cmd[sig];
    if (NIL_P(cmd) || cmd == 0) rb_exc_raise(signal_exc(sig));
    if (cmd == Qtrue || cmd == Qfalse) return;
    if (STRING_P(cmd)) {
        if (!strcmp(RSTRING_PTR(cmd), "EXIT")) rb_exit(0);
        return;
    }
    VALUE a = INT2FIX(sig);
    rb_proc_call(cmd, rb_ary_new_from_values(1, &a));
}
static void run_traps(void) {
    rb13_sig_pending = 0;
    for (int s = 1; s < NSIG_RB; s++) {
        while (sig_hits[s] > 0) {
            sig_hits[s]--;
            deliver(s);
        }
    }
}
static int sig_arg(VALUE v) {
    if (FIXNUM_P(v)) {
        int n = (int)FIX2LONG(v);
        if (n < 0 || n >= NSIG_RB) rb_raise(rb_eArgError, "invalid signal number (%d)", n);
        return n;
    }
    const char *s = SYMBOL_P(v) ? rb_id2name(rb_sym2id(v)) : RSTRING_PTR(rb13_str_cstr(rb_String(v)));
    const char *n = s;
    if (!strncmp(n, "SIG", 3)) n += 3;
    int no = rb13_signo(n);
    if (no < 0) rb_raise(rb_eArgError, "unsupported signal `SIG%s'", n);
    return no;
}
static VALUE cmd_to_ruby(int sig) {
    VALUE c = trap_cmd[sig];
    if (NIL_P(c) || c == 0) return ruby_default_sig(sig) ? rb_str_new_cstr("DEFAULT") : rb_str_new_cstr("SYSTEM_DEFAULT");
    if (c == Qtrue) return rb_str_new_cstr("IGNORE");
    if (c == Qfalse) return rb_str_new_cstr("SYSTEM_DEFAULT");
    return c;
}
static VALUE sig_trap(int argc, const VALUE *argv, VALUE self) {
    (void)self;
    rb13_check_arity(argc, 1, 2);
    int sig = sig_arg(argv[0]);
    if (sig == 4 || sig == 8 || sig == 10 || sig == 11 || sig == 26)
        rb_raise(rb_eArgError, "can't trap reserved signal: SIG%s", ruby_signal_name(sig));
    if (sig == 9 || sig == 17) rb_syserr_fail(22, ruby_signal_name(sig));
    VALUE cmd;
    if (argc == 1) {
        if (!rb_block_given_p()) rb_raise(rb_eArgError, "tried to create Proc object without a block");
        cmd = rb_block_proc();
    } else cmd = argv[1];
    VALUE old = cmd_to_ruby(sig);
    VALUE store;
    rb13_sighandler_t h;
    if (NIL_P(cmd)) { store = Qtrue; h = RB13_SIG_IGN; }
    else if (STRING_P(cmd) || SYMBOL_P(cmd)) {
        const char *c = SYMBOL_P(cmd) ? rb_id2name(rb_sym2id(cmd)) : RSTRING_PTR(rb13_str_cstr(cmd));
        if (!*c || !strcmp(c, "SIG_IGN") || !strcmp(c, "IGNORE")) { store = Qtrue; h = RB13_SIG_IGN; }
        else if (!strcmp(c, "SIG_DFL") || !strcmp(c, "DEFAULT")) {
            store = Qnil;
            h = ruby_default_sig(sig) ? rb13_sighandler : RB13_SIG_DFL;
        } else if (!strcmp(c, "SYSTEM_DEFAULT")) { store = Qfalse; h = RB13_SIG_DFL; }
        else if (!strcmp(c, "EXIT")) { store = rb_str_freeze(rb_str_new_cstr("EXIT")); h = rb13_sighandler; }
        else rb_raise(rb_eArgError, "wrong trap - %s", c);
    } else {
        if (!RTEST(rb_obj_is_proc(cmd)) && !rb_respond_to(cmd, rb13_id_call))
            rb_raise(rb_eArgError, "wrong trap - %s", RSTRING_PTR(rb_inspect(cmd)));
        store = RTEST(rb_obj_is_proc(cmd)) ? cmd : rb_funcall(cmd, rb_intern("method"), 1, ID2SYM(rb13_id_call));
        if (!RTEST(rb_obj_is_proc(store))) store = rb_funcall(store, rb_intern("to_proc"), 0);
        h = rb13_sighandler;
    }
    trap_cmd[sig] = store;
    if (sig != 0) {
        if (signal(sig, h) == RB13_SIG_ERR) rb_sys_fail("signal");
        ruby_handled[sig] = h == rb13_sighandler;
    }
    return old;
}
static VALUE sig_list(VALUE self) {
    (void)self;
    VALUE h = rb_hash_new();
    for (int i = 0; signames[i].name; i++) rb_hash_aset(h, rb_str_new_cstr(signames[i].name), INT2FIX(signames[i].no));
    return h;
}
static VALUE sig_signame(VALUE self, VALUE n) {
    (void)self;
    const char *s = NUM2INT(n) == 0 ? "EXIT" : ruby_signal_name(NUM2INT(n));
    return s ? rb_str_new_cstr(s) : Qnil;
}
void rb_trap_exit(void) {
    VALUE c = trap_cmd[0];
    if (NIL_P(c) || c == 0 || c == Qtrue || c == Qfalse) return;
    trap_cmd[0] = Qnil;
    if (RTEST(rb_obj_is_proc(c))) {
        VALUE a = INT2FIX(0);
        rb_proc_call(c, rb_ary_new_from_values(1, &a));
    }
}
void ruby_default_signal(int sig) {
    signal(sig, RB13_SIG_DFL);
    raise(sig);
}
void ruby_sig_finalize(void) {
    for (int s = 1; s < NSIG_RB; s++)
        if (ruby_handled[s]) { signal(s, RB13_SIG_DFL); ruby_handled[s] = 0; }
}
/* SignalException.new(sig [, nome]) e Interrupt.new(msg) */
static VALUE sigexc_initialize(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 1, 2);
    int no;
    VALUE msg;
    if (FIXNUM_P(argv[0])) {
        no = (int)FIX2LONG(argv[0]);
        if (no < 0 || no >= NSIG_RB) rb_raise(rb_eArgError, "invalid signal number (%d)", no);
        const char *n = ruby_signal_name(no);
        msg = argc > 1 ? rb_String(argv[1]) : n ? rb_sprintf("SIG%s", n) : rb_sprintf("SIG%d", no);
    } else {
        if (argc > 1) rb_error_arity(argc, 1, 1);
        VALUE s = SYMBOL_P(argv[0]) ? rb_sym2str(argv[0]) : rb_String(argv[0]);
        const char *p = RSTRING_PTR(rb13_str_cstr(s));
        const char *n = !strncmp(p, "SIG", 3) ? p + 3 : p;
        no = rb13_signo(n);
        if (no <= 0) rb_raise(rb_eArgError, "unsupported signal `SIG%s'", n);
        msg = rb_sprintf("SIG%s", n);
    }
    rb_call_super(1, &msg);
    rb_ivar_set(self, rb_intern("signo"), INT2FIX(no));
    return self;
}
static VALUE sigexc_signo(VALUE self) { return rb_attr_get(self, rb_intern("signo")); }
static VALUE interrupt_initialize(int argc, const VALUE *argv, VALUE self) {
    rb13_check_arity(argc, 0, 1);
    VALUE a[2] = {INT2FIX(2), argc ? argv[0] : rb_str_new_cstr("Interrupt")};
    rb_call_super(2, a);
    return self;
}
static VALUE sigexc_alloc_init_exc(VALUE self) { return rb_funcall(self, rb_intern("message"), 0); }

/* ------------------------------------------------------------------ ganchos de evento */
typedef uint32_t rb_event_flag_t;
typedef struct rb_trace_arg_struct {
    rb_event_flag_t event;
    rb13_thread_t *th;
    rb13_frame_t *cfp;
    VALUE self;
    ID id, called_id;
    VALUE klass, data, path;
    int lineno;
} rb_trace_arg_t;
typedef void (*rb_event_hook_func_t)(rb_event_flag_t evflag, VALUE data, VALUE self, ID mid, VALUE klass);
typedef void (*rb_event_hook_raw_t)(VALUE data, const rb_trace_arg_t *arg);
typedef struct hook {
    void (*func)();
    rb_event_flag_t events;
    VALUE data;
    int raw, removed;
    rb13_thread_t *th;
    struct hook *next;
} hook_t;
static hook_t *hooks;
static int hooks_running, hooks_dirty;
uint32_t rb13_event_mask;
static void recompute_mask(void) {
    uint32_t m = 0;
    for (hook_t *h = hooks; h; h = h->next) if (!h->removed) m |= h->events;
    rb13_event_mask = m;
}
static void purge_hooks(void) {
    if (hooks_running || !hooks_dirty) return;
    for (hook_t **p = &hooks; *p;) {
        if ((*p)->removed) { hook_t *d = *p; *p = d->next; free(d); }
        else p = &(*p)->next;
    }
    hooks_dirty = 0;
}
static void mark_hooks(void) {
    for (hook_t *h = hooks; h; h = h->next) rb_gc_mark(h->data);
}
static void add_hook(void (*func)(), rb_event_flag_t events, VALUE data, int flags, rb13_thread_t *th) {
    hook_t *h = calloc(1, sizeof *h);
    h->func = func;
    h->events = events;
    h->data = data;
    h->raw = (flags & 4) != 0;
    h->th = th;
    hook_t **p = &hooks;
    while (*p) p = &(*p)->next;
    *p = h;
    recompute_mask();
}
static int remove_hooks(void (*func)(), int match_data, VALUE data, rb13_thread_t *th, int match_th) {
    int n = 0;
    for (hook_t *h = hooks; h; h = h->next) {
        if (h->removed) continue;
        if (func && h->func != func) continue;
        if (match_data && h->data != data) continue;
        if (match_th && h->th != th) continue;
        h->removed = 1;
        n++;
    }
    hooks_dirty = 1;
    recompute_mask();
    purge_hooks();
    return n;
}
void rb_add_event_hook(rb_event_hook_func_t func, rb_event_flag_t events, VALUE data) {
    add_hook((void (*)())func, events, data, 0, NULL);
}
void rb_add_event_hook2(rb_event_hook_func_t func, rb_event_flag_t events, VALUE data, int hook_flag) {
    add_hook((void (*)())func, events, data, hook_flag, NULL);
}
int rb_remove_event_hook(rb_event_hook_func_t func) { return remove_hooks((void (*)())func, 0, Qnil, NULL, 0); }
int rb_remove_event_hook_with_data(rb_event_hook_func_t func, VALUE data) { return remove_hooks((void (*)())func, 1, data, NULL, 0); }
void rb_thread_add_event_hook(VALUE thval, rb_event_hook_func_t func, rb_event_flag_t events, VALUE data) {
    add_hook((void (*)())func, events, data, 0, th_of(thval));
}
void rb_thread_add_event_hook2(VALUE thval, rb_event_hook_func_t func, rb_event_flag_t events, VALUE data, int hook_flag) {
    add_hook((void (*)())func, events, data, hook_flag, th_of(thval));
}
int rb_thread_remove_event_hook(VALUE thval, rb_event_hook_func_t func) {
    return remove_hooks((void (*)())func, 0, Qnil, th_of(thval), 1);
}
int rb_thread_remove_event_hook_with_data(VALUE thval, rb_event_hook_func_t func, VALUE data) {
    return remove_hooks((void (*)())func, 1, data, th_of(thval), 1);
}
void rb13_exec_event_hooks(uint32_t ev, VALUE self, ID mid, VALUE klass, VALUE data) {
    rb13_thread_t *t = rb13_th;
    if (!t || t->trace_running || !(rb13_event_mask & ev)) return;
    rb_trace_arg_t ta;
    ta.event = ev;
    ta.th = t;
    ta.cfp = t->cfp;
    ta.self = self;
    ta.id = mid;
    ta.called_id = mid && t->cfp && t->cfp->mid ? t->cfp->mid : mid;
    ta.klass = klass;
    ta.data = data;
    ta.path = Qnil;
    ta.lineno = rb13_cur_line();
    t->trace_running = 1;
    hooks_running++;
    VALUE saved_err = t->errinfo;
    rb13_tag_t tag;
    RB13_PUSH_TAG(tag);
    int st = RB13_EXEC_TAG(tag);
    if (st == 0) {
        rb13_thread_t *root = root_of(t);
        for (hook_t *h = hooks; h; h = h->next) {
            if (h->removed || !(h->events & ev)) continue;
            if (h->th && h->th != root) continue;
            if (h->raw) ((rb_event_hook_raw_t)h->func)(h->data, &ta);
            else ((rb_event_hook_func_t)h->func)(ev, h->data, self, mid, klass);
        }
    }
    RB13_POP_TAG(tag);
    hooks_running--;
    t->trace_running = 0;
    purge_hooks();
    if (st) rb13_jump(st, tag.val, tag.target);
    if (ev != 0x80) t->errinfo = saved_err;
}

/* rb_tracearg_* */
static const struct { uint32_t ev; const char *name; } evnames[] = {
    {0x01, "line"}, {0x02, "class"}, {0x04, "end"}, {0x08, "call"}, {0x10, "return"}, {0x20, "c_call"},
    {0x40, "c_return"}, {0x80, "raise"}, {0x100, "b_call"}, {0x200, "b_return"}, {0x400, "thread_begin"},
    {0x800, "thread_end"}, {0x1000, "fiber_switch"}, {0x2000, "script_compiled"}, {0, NULL}};
static VALUE ev_sym(uint32_t ev) {
    for (int i = 0; evnames[i].name; i++) if (evnames[i].ev == ev) return ID2SYM(rb_intern(evnames[i].name));
    return Qnil;
}
static uint32_t ev_from_sym(VALUE s) {
    ID id = rb_sym2id(rb_to_symbol(s));
    const char *n = rb_id2name(id);
    for (int i = 0; evnames[i].name; i++) if (!strcmp(evnames[i].name, n)) return evnames[i].ev;
    if (!strcmp(n, "a_call")) return 0x08 | 0x20 | 0x100;
    if (!strcmp(n, "a_return")) return 0x10 | 0x40 | 0x200;
    rb_raise(rb_eArgError, "unknown event: %s", n);
}
rb_event_flag_t rb_tracearg_event_flag(rb_trace_arg_t *a) { return a->event; }
VALUE rb_tracearg_event(rb_trace_arg_t *a) { return ev_sym(a->event); }
VALUE rb_tracearg_lineno(rb_trace_arg_t *a) { return INT2FIX(a->lineno); }
VALUE rb_tracearg_path(rb_trace_arg_t *a) {
    if (NIL_P(a->path)) {
        const char *f = NULL;
        for (rb13_frame_t *fr = a->cfp; fr; fr = fr->prev) if (fr->file) { f = fr->file; break; }
        a->path = rb_str_new_cstr(f ? f : rb13_cur_file());
    }
    return a->path;
}
VALUE rb_tracearg_method_id(rb_trace_arg_t *a) { return a->id ? ID2SYM(a->id) : Qnil; }
VALUE rb_tracearg_callee_id(rb_trace_arg_t *a) { return a->called_id ? ID2SYM(a->called_id) : Qnil; }
VALUE rb_tracearg_defined_class(rb_trace_arg_t *a) {
    VALUE k = a->klass;
    if (!k) return Qnil;
    if (TYPE_P(k, T_ICLASS)) k = rb13_iclass_module(k);
    return k;
}
VALUE rb_tracearg_binding(rb_trace_arg_t *a) {
    if (a->event & (0x20 | 0x40)) return Qnil;
    return rb13_binding_for_frame(a->cfp);
}
VALUE rb_tracearg_self(rb_trace_arg_t *a) { return a->self; }
VALUE rb_tracearg_return_value(rb_trace_arg_t *a) {
    if (!(a->event & (0x10 | 0x40 | 0x200))) rb_raise(rb_eRuntimeError, "not supported by this event");
    return a->data;
}
VALUE rb_tracearg_raised_exception(rb_trace_arg_t *a) {
    if (!(a->event & 0x80)) rb_raise(rb_eRuntimeError, "not supported by this event");
    return a->data;
}
VALUE rb_tracearg_object(rb_trace_arg_t *a) {
    /* só NEWOBJ/FREEOBJ trazem objeto; este runtime não emite esses eventos internos */
    (void)a;
    rb_raise(rb_eRuntimeError, "not supported by this event");
}

/* TracePoint */
typedef struct {
    rb_event_flag_t events;
    rb13_thread_t *target;
    void (*func)(VALUE tpval, void *data);
    void *data;
    VALUE proc, self;
    int enabled;
    rb_trace_arg_t *cur;
} tpdata;
static void tp_mark(void *p) { rb_gc_mark(((tpdata *)p)->proc); }
static size_t tp_size(const void *p) { (void)p; return sizeof(tpdata); }
static const rb_data_type_t tp_type = {"tracepoint", {tp_mark, RUBY_DEFAULT_FREE, tp_size, {0, 0}}, NULL, NULL, 0};
static tpdata *get_tp(VALUE v) { return rb_check_typeddata(v, &tp_type); }
static void tp_hook(VALUE tpval, const rb_trace_arg_t *ta) {
    tpdata *tp = get_tp(tpval);
    rb_trace_arg_t *old = tp->cur;
    tp->cur = (rb_trace_arg_t *)ta;
    rb13_tag_t tag;
    RB13_PUSH_TAG(tag);
    int st = RB13_EXEC_TAG(tag);
    if (st == 0) {
        if (tp->func) tp->func(tpval, tp->data);
        else rb_proc_call(tp->proc, rb_ary_new_from_values(1, &tpval));
    }
    RB13_POP_TAG(tag);
    tp->cur = old;
    if (st) rb13_jump(st, tag.val, tag.target);
}
static VALUE tp_new(VALUE klass, rb13_thread_t *target, rb_event_flag_t events, void (*func)(VALUE, void *), void *data, VALUE proc) {
    tpdata *tp = ruby_xcalloc(1, sizeof *tp);
    tp->events = events;
    tp->target = target;
    tp->func = func;
    tp->data = data;
    tp->proc = proc;
    VALUE v = rb_data_typed_object_wrap(klass, tp, &tp_type);
    tp->self = v;
    return v;
}
VALUE rb_tracepoint_new(VALUE target_thread, rb_event_flag_t events, void (*func)(VALUE, void *), void *data) {
    rb13_thread_t *t = NIL_P(target_thread) || !target_thread ? NULL : th_of(target_thread);
    return tp_new(cTracePoint, t, events, func, data, Qnil);
}
VALUE rb_tracepoint_enable(VALUE tpval) {
    tpdata *tp = get_tp(tpval);
    if (!tp->enabled) {
        add_hook((void (*)())tp_hook, tp->events, tpval, 4, tp->target);
        tp->enabled = 1;
    }
    return Qundef;
}
VALUE rb_tracepoint_disable(VALUE tpval) {
    tpdata *tp = get_tp(tpval);
    if (tp->enabled) {
        remove_hooks((void (*)())tp_hook, 1, tpval, NULL, 0);
        tp->enabled = 0;
    }
    return Qundef;
}
VALUE rb_tracepoint_enabled_p(VALUE tpval) { return RB_BOOL(get_tp(tpval)->enabled); }
rb_trace_arg_t *rb_tracearg_from_tracepoint(VALUE tpval) {
    tpdata *tp = get_tp(tpval);
    if (!tp->cur) rb_raise(rb_eRuntimeError, "access from outside");
    return tp->cur;
}
static VALUE tp_s_new(int argc, const VALUE *argv, VALUE klass) {
    if (!rb_block_given_p()) rb_raise(rb_eArgError, "must be called with a block");
    rb_event_flag_t ev = 0;
    for (int i = 0; i < argc; i++) ev |= ev_from_sym(argv[i]);
    if (!ev) ev = 0x3fff;
    return tp_new(klass, NULL, ev, NULL, NULL, rb_block_proc());
}
static VALUE tp_s_trace(int argc, const VALUE *argv, VALUE klass) {
    VALUE tp = tp_s_new(argc, argv, klass);
    rb_tracepoint_enable(tp);
    return tp;
}
static VALUE tp_disable_v(VALUE tp) { rb_tracepoint_disable(tp); return Qnil; }
static VALUE tp_enable_v(VALUE tp) { rb_tracepoint_enable(tp); return Qnil; }
static VALUE tp_yield(VALUE a) { (void)a; return rb_yield(Qundef); }
static VALUE tp_enable(int argc, const VALUE *argv, VALUE self) {
    (void)argc; (void)argv;
    VALUE was = rb_tracepoint_enabled_p(self);
    rb_tracepoint_enable(self);
    if (rb_block_given_p()) return rb_ensure(tp_yield, Qnil, RTEST(was) ? tp_enable_v : tp_disable_v, self);
    return was;
}
static VALUE tp_disable(VALUE self) {
    VALUE was = rb_tracepoint_enabled_p(self);
    rb_tracepoint_disable(self);
    if (rb_block_given_p()) return rb_ensure(tp_yield, Qnil, RTEST(was) ? tp_enable_v : tp_disable_v, self);
    return was;
}
static VALUE tp_enabled_m(VALUE self) { return rb_tracepoint_enabled_p(self); }
#define TPA(name) static VALUE tp_##name(VALUE self) { return rb_tracearg_##name(rb_tracearg_from_tracepoint(self)); }
TPA(event)
TPA(lineno)
TPA(path)
TPA(method_id)
TPA(callee_id)
TPA(defined_class)
TPA(binding)
TPA(self)
TPA(return_value)
TPA(raised_exception)
static VALUE tp_inspect(VALUE self) {
    tpdata *tp = get_tp(self);
    if (!tp->cur) return rb_str_new_cstr(tp->enabled ? "#<TracePoint:enabled>" : "#<TracePoint:disabled>");
    rb_trace_arg_t *a = tp->cur;
    VALUE ev = rb_tracearg_event(a);
    VALUE path = rb_tracearg_path(a);
    if (a->event & (0x08 | 0x10 | 0x20 | 0x40))
        return rb_sprintf("#<TracePoint:%s `%s'@%s:%d>", rb_id2name(rb_sym2id(ev)), a->id ? rb_id2name(a->id) : "",
                          RSTRING_PTR(path), a->lineno);
    return rb_sprintf("#<TracePoint:%s@%s:%d>", rb_id2name(rb_sym2id(ev)), RSTRING_PTR(path), a->lineno);
}
static VALUE tp_s_stat(VALUE k) {
    (void)k;
    VALUE h = rb_hash_new();
    long n = 0;
    for (hook_t *x = hooks; x; x = x->next) if (!x->removed) n++;
    rb_hash_aset(h, ID2SYM(rb_intern("hooks")), LONG2NUM(n));
    return h;
}

/* ------------------------------------------------------------------ inspetor de depuração */
typedef struct {
    VALUE locs;        /* Thread::Backtrace::Location */
    VALUE contexts;    /* [self, classe, binding, iseq] por frame */
} rb_debug_inspector_t;
typedef VALUE (*rb_debug_inspector_func_t)(const rb_debug_inspector_t *, void *);
VALUE rb_debug_inspector_open(rb_debug_inspector_func_t func, void *data) {
    rb_debug_inspector_t dc;
    VALUE bt = rb13_backtrace_ary(0);
    dc.locs = rb13_locations_from_backtrace(bt);
    dc.contexts = rb_ary_new();
    for (rb13_frame_t *f = rb13_th->cfp; f; f = f->prev) {
        if (f->flags & FR_TOP && !f->prev && !f->file) continue;
        VALUE klass = f->klass ? f->klass : Qnil;
        if (!NIL_P(klass) && TYPE_P(klass, T_ICLASS)) klass = rb13_iclass_module(klass);
        VALUE b = (f->flags & FR_CFUNC) ? Qnil : rb13_binding_for_frame(f);
        VALUE ctx[4] = {f->self, klass, b, Qnil};   /* sem ISeq: o interpretador executa a árvore do parser */
        rb_ary_push(dc.contexts, rb_ary_new_from_values(4, ctx));
    }
    volatile VALUE keep1 = dc.locs, keep2 = dc.contexts;
    VALUE r = func(&dc, data);
    (void)keep1; (void)keep2;
    return r;
}
static VALUE dc_frame(const rb_debug_inspector_t *dc, long index, int field) {
    if (index < 0 || index >= RARRAY_LEN(dc->contexts)) rb_raise(rb_eArgError, "no such frame");
    return RARRAY_AREF(RARRAY_AREF(dc->contexts, index), field);
}
VALUE rb_debug_inspector_frame_self_get(const rb_debug_inspector_t *dc, long index) { return dc_frame(dc, index, 0); }
VALUE rb_debug_inspector_frame_class_get(const rb_debug_inspector_t *dc, long index) { return dc_frame(dc, index, 1); }
VALUE rb_debug_inspector_frame_binding_get(const rb_debug_inspector_t *dc, long index) { return dc_frame(dc, index, 2); }
VALUE rb_debug_inspector_frame_iseq_get(const rb_debug_inspector_t *dc, long index) { return dc_frame(dc, index, 3); }
VALUE rb_debug_inspector_backtrace_locations(const rb_debug_inspector_t *dc) { return dc->locs; }

/* ------------------------------------------------------------------ rb_profile_frames */
typedef struct {
    ID mid;
    VALUE klass;
    VALUE path;
    int flags, line, singleton;
} pframe;
static void pframe_mark(void *p) { pframe *f = p; rb_gc_mark(f->klass); rb_gc_mark(f->path); }
static size_t pframe_size(const void *p) { (void)p; return sizeof(pframe); }
static const rb_data_type_t pframe_type = {"profile_frame", {pframe_mark, RUBY_DEFAULT_FREE, pframe_size, {0, 0}}, NULL, NULL, 0};
static st_table *pframe_cache;
static VALUE pframe_for(rb13_frame_t *f) {
    if (!pframe_cache) pframe_cache = st_init_strtable();
    char key[96];
    snprintf(key, sizeof key, "%p:%lu:%p:%d", (void *)f->me, (unsigned long)f->mid, (void *)f->file, f->flags & (FR_BLOCK | FR_CLASS | FR_TOP | FR_EVAL | FR_CFUNC));
    st_data_t v;
    if (st_lookup(pframe_cache, (st_data_t)key, &v)) return (VALUE)v;
    pframe *p = ruby_xcalloc(1, sizeof *p);
    p->mid = f->mid;
    p->klass = f->klass ? f->klass : Qnil;
    if (!NIL_P(p->klass) && TYPE_P(p->klass, T_ICLASS)) p->klass = rb13_iclass_module(p->klass);
    p->path = rb_str_freeze(rb_str_new_cstr(f->file ? f->file : rb13_cur_file()));
    p->flags = f->flags;
    p->line = f->me && f->me->def ? f->me->def->line : f->line;
    p->singleton = !NIL_P(p->klass) && (RBASIC(p->klass)->flags & FL_SINGLETON) != 0;
    VALUE obj = rb_data_typed_object_wrap(rb_cObject, p, &pframe_type);
    rb_obj_hide(obj);
    rb_gc_register_mark_object(obj);
    st_insert(pframe_cache, (st_data_t)rb13_strdup(key), (st_data_t)obj);
    return obj;
}
int rb_profile_frames(int start, int limit, VALUE *buff, int *lines) {
    int i = 0;
    for (rb13_frame_t *f = rb13_th ? rb13_th->cfp : NULL; f && i < limit; f = f->prev) {
        if (f->flags & FR_TOP && !f->prev && !f->file) continue;
        if (start > 0) { start--; continue; }
        buff[i] = pframe_for(f);
        if (lines) lines[i] = f->line;
        i++;
    }
    return i;
}
static pframe *get_pframe(VALUE v) { return rb_check_typeddata(v, &pframe_type); }
static VALUE pf_base_label_str(pframe *p) {
    if (p->flags & FR_CLASS) return rb_str_new_cstr("<class>");
    if (p->mid) return rb_str_new_cstr(rb_id2name(p->mid));
    if (p->flags & FR_EVAL) return rb_str_new_cstr("eval");
    return rb_str_new_cstr("<main>");
}
VALUE rb_profile_frame_path(VALUE frame) { return get_pframe(frame)->path; }
VALUE rb_profile_frame_absolute_path(VALUE frame) {
    pframe *p = get_pframe(frame);
    extern VALUE rb_file_expand_path(VALUE fname, VALUE dname);
    if (p->flags & FR_CFUNC) return Qnil;
    return rb_file_expand_path(p->path, Qnil);
}
VALUE rb_profile_frame_base_label(VALUE frame) { return pf_base_label_str(get_pframe(frame)); }
VALUE rb_profile_frame_label(VALUE frame) {
    pframe *p = get_pframe(frame);
    VALUE b = pf_base_label_str(p);
    if (p->flags & FR_BLOCK) { VALUE s = rb_str_new_cstr("block in "); rb_str_append(s, b); return s; }
    return b;
}
VALUE rb_profile_frame_first_lineno(VALUE frame) { return INT2FIX(get_pframe(frame)->line); }
VALUE rb_profile_frame_classpath(VALUE frame) {
    pframe *p = get_pframe(frame);
    if (NIL_P(p->klass) || !p->klass) return Qnil;
    VALUE k = p->klass;
    if (p->singleton) {
        VALUE att = rb13_singleton_attached(k);
        if (TYPE_P(att, T_CLASS) || TYPE_P(att, T_MODULE)) return rb_class_path(att);
        return rb_sprintf("#<Class:%p>", (void *)k);
    }
    return rb_class_path(k);
}
VALUE rb_profile_frame_singleton_method_p(VALUE frame) { return RB_BOOL(get_pframe(frame)->singleton); }
VALUE rb_profile_frame_method_name(VALUE frame) {
    pframe *p = get_pframe(frame);
    return p->mid ? rb_str_new_cstr(rb_id2name(p->mid)) : Qnil;
}
VALUE rb_profile_frame_qualified_method_name(VALUE frame) {
    pframe *p = get_pframe(frame);
    VALUE mn = rb_profile_frame_method_name(frame);
    if (NIL_P(mn)) return Qnil;
    VALUE cp = rb_profile_frame_classpath(frame);
    if (NIL_P(cp)) return mn;
    VALUE s = rb_str_dup(cp);
    rb_str_cat_cstr(s, p->singleton ? "." : "#");
    rb_str_append(s, mn);
    return s;
}
VALUE rb_profile_frame_full_label(VALUE frame) {
    pframe *p = get_pframe(frame);
    VALUE q = rb_profile_frame_qualified_method_name(frame);
    if (NIL_P(q)) return rb_profile_frame_label(frame);
    if (p->flags & FR_BLOCK) { VALUE s = rb_str_new_cstr("block in "); rb_str_append(s, q); return s; }
    return q;
}

/* ------------------------------------------------------------------ jobs adiados (seguros em tratador de sinal) */
#define PJOB_MAX 1024
typedef void (*rb_postponed_job_func_t)(void *arg);
static struct { rb_postponed_job_func_t func; void *data; } pjobs[PJOB_MAX];
static volatile int pjob_count;
int rb_postponed_job_register(unsigned int flags, rb_postponed_job_func_t func, void *data) {
    (void)flags;
    int i = __atomic_fetch_add(&pjob_count, 1, __ATOMIC_SEQ_CST);
    if (i >= PJOB_MAX) { __atomic_fetch_sub(&pjob_count, 1, __ATOMIC_SEQ_CST); return 0; }
    pjobs[i].data = data;
    __atomic_store_n(&pjobs[i].func, func, __ATOMIC_RELEASE);
    pjob_pending = 1;
    return 1;
}
int rb_postponed_job_register_one(unsigned int flags, rb_postponed_job_func_t func, void *data) {
    int n = pjob_count < PJOB_MAX ? pjob_count : PJOB_MAX;
    for (int i = 0; i < n; i++)
        if (__atomic_load_n(&pjobs[i].func, __ATOMIC_ACQUIRE) == func) { pjobs[i].data = data; return 2; }
    return rb_postponed_job_register(flags, func, data);
}
static void run_postponed_jobs(void) {
    static int running;
    if (running) return;
    running = 1;
    pjob_pending = 0;
    for (;;) {
        int n = __atomic_load_n(&pjob_count, __ATOMIC_ACQUIRE);
        if (n <= 0) break;
        if (n > PJOB_MAX) n = PJOB_MAX;
        rb_postponed_job_func_t f = __atomic_load_n(&pjobs[n - 1].func, __ATOMIC_ACQUIRE);
        if (!f) continue;   /* registro em andamento: o tratador ainda grava o par */
        void *d = pjobs[n - 1].data;
        pjobs[n - 1].func = NULL;
        __atomic_fetch_sub(&pjob_count, 1, __ATOMIC_SEQ_CST);
        f(d);
    }
    running = 0;
}

/* ------------------------------------------------------------------ travas nativas */
typedef rb13_mutex_t rb_nativethread_lock_t;
void rb_nativethread_lock_initialize(rb_nativethread_lock_t *l) { pthread_mutex_init(l, NULL); }
void rb_nativethread_lock_destroy(rb_nativethread_lock_t *l) { pthread_mutex_destroy(l); }
void rb_nativethread_lock_lock(rb_nativethread_lock_t *l) { pthread_mutex_lock(l); }
void rb_nativethread_lock_unlock(rb_nativethread_lock_t *l) { pthread_mutex_unlock(l); }
rb13_pthread_t rb_nativethread_self(void) { return pthread_self(); }

/* ------------------------------------------------------------------ inicialização */
static void mark_thr_roots(void) {
    for (int i = 0; i < NSIG_RB; i++) rb_gc_mark(trap_cmd[i]);
    mark_hooks();
}
static VALUE thr_marker_obj;
static void marker_mark(void *p) { (void)p; mark_thr_roots(); }
static const rb_data_type_t marker_type = {"thread_roots", {marker_mark, NULL, NULL, {0, 0}}, NULL, NULL, 0};
void rb13_init_thread(void) {
    thr_init_locks();
    slice_start = now_ns();
    for (int i = 0; i < NSIG_RB; i++) trap_cmd[i] = Qnil;
    thr_marker_obj = rb_data_typed_object_wrap(0, (void *)1, &marker_type);
    rb_gc_register_mark_object(thr_marker_obj);

    rb_cThread = rb_define_class("Thread", rb_cObject);
    rb_define_alloc_func(rb_cThread, thread_alloc);
    rb_define_singleton_method(rb_cThread, "new", (VALUE(*)())thread_s_new, -1);
    rb_define_singleton_method(rb_cThread, "start", (VALUE(*)())thread_s_start, -1);
    rb_define_singleton_method(rb_cThread, "fork", (VALUE(*)())thread_s_start, -1);
    rb_define_singleton_method(rb_cThread, "current", (VALUE(*)())thread_s_current, 0);
    rb_define_singleton_method(rb_cThread, "main", (VALUE(*)())thread_s_main, 0);
    rb_define_singleton_method(rb_cThread, "list", (VALUE(*)())thread_s_list, 0);
    rb_define_singleton_method(rb_cThread, "pass", (VALUE(*)())thread_s_pass, 0);
    rb_define_singleton_method(rb_cThread, "stop", (VALUE(*)())thread_s_stop, 0);
    rb_define_singleton_method(rb_cThread, "kill", (VALUE(*)())thread_s_kill, 1);
    rb_define_singleton_method(rb_cThread, "exit", (VALUE(*)())thread_s_exit, 0);
    rb_define_singleton_method(rb_cThread, "abort_on_exception", (VALUE(*)())thread_s_abort_get, 0);
    rb_define_singleton_method(rb_cThread, "abort_on_exception=", (VALUE(*)())thread_s_abort_set, 1);
    rb_define_singleton_method(rb_cThread, "report_on_exception", (VALUE(*)())thread_s_report_get, 0);
    rb_define_singleton_method(rb_cThread, "report_on_exception=", (VALUE(*)())thread_s_report_set, 1);
    rb_define_singleton_method(rb_cThread, "handle_interrupt", (VALUE(*)())thread_s_handle_interrupt, 1);
    rb_define_singleton_method(rb_cThread, "pending_interrupt?", (VALUE(*)())thread_s_pending_p, -1);
    rb_define_method(rb_cThread, "initialize", (VALUE(*)())thread_initialize, -1);
    rb_define_method(rb_cThread, "join", (VALUE(*)())thread_join, -1);
    rb_define_method(rb_cThread, "value", (VALUE(*)())thread_value, 0);
    rb_define_method(rb_cThread, "alive?", (VALUE(*)())thread_alive_p, 0);
    rb_define_method(rb_cThread, "stop?", (VALUE(*)())thread_stop_p, 0);
    rb_define_method(rb_cThread, "status", (VALUE(*)())thread_status, 0);
    rb_define_method(rb_cThread, "kill", (VALUE(*)())thread_kill_m, 0);
    rb_define_method(rb_cThread, "terminate", (VALUE(*)())thread_kill_m, 0);
    rb_define_method(rb_cThread, "exit", (VALUE(*)())thread_kill_m, 0);
    rb_define_method(rb_cThread, "raise", (VALUE(*)())thread_raise, -1);
    rb_define_method(rb_cThread, "wakeup", (VALUE(*)())thread_wakeup_m, 0);
    rb_define_method(rb_cThread, "run", (VALUE(*)())thread_run_m, 0);
    rb_define_method(rb_cThread, "[]", (VALUE(*)())thread_aref, 1);
    rb_define_method(rb_cThread, "[]=", (VALUE(*)())thread_aset, 2);
    rb_define_method(rb_cThread, "fetch", (VALUE(*)())thread_fetch, -1);
    rb_define_method(rb_cThread, "key?", (VALUE(*)())thread_key_p, 1);
    rb_define_method(rb_cThread, "keys", (VALUE(*)())thread_keys, 0);
    rb_define_method(rb_cThread, "thread_variable_get", (VALUE(*)())thread_var_get, 1);
    rb_define_method(rb_cThread, "thread_variable_set", (VALUE(*)())thread_var_set, 2);
    rb_define_method(rb_cThread, "thread_variable?", (VALUE(*)())thread_var_p, 1);
    rb_define_method(rb_cThread, "thread_variables", (VALUE(*)())thread_vars, 0);
    rb_define_method(rb_cThread, "name", (VALUE(*)())thread_name, 0);
    rb_define_method(rb_cThread, "name=", (VALUE(*)())thread_set_name, 1);
    rb_define_method(rb_cThread, "inspect", (VALUE(*)())thread_inspect, 0);
    rb_define_method(rb_cThread, "to_s", (VALUE(*)())thread_inspect, 0);
    rb_define_method(rb_cThread, "abort_on_exception", (VALUE(*)())thread_abort_get, 0);
    rb_define_method(rb_cThread, "abort_on_exception=", (VALUE(*)())thread_abort_set, 1);
    rb_define_method(rb_cThread, "report_on_exception", (VALUE(*)())thread_report_get, 0);
    rb_define_method(rb_cThread, "report_on_exception=", (VALUE(*)())thread_report_set, 1);
    rb_define_method(rb_cThread, "priority", (VALUE(*)())thread_priority, 0);
    rb_define_method(rb_cThread, "priority=", (VALUE(*)())thread_set_priority, 1);
    rb_define_method(rb_cThread, "group", (VALUE(*)())thread_group, 0);
    rb_define_method(rb_cThread, "safe_level", (VALUE(*)())thread_safe_level, 0);
    rb_define_method(rb_cThread, "backtrace", (VALUE(*)())thread_backtrace, -1);
    rb_define_method(rb_cThread, "backtrace_locations", (VALUE(*)())thread_backtrace_locations, -1);
    rb_define_method(rb_cThread, "pending_interrupt?", (VALUE(*)())thread_pending_p, -1);
    rb_define_method(rb_cThread, "===", (VALUE(*)())thread_eqq, 1);

    cThreadGroup = rb_define_class("ThreadGroup", rb_cObject);
    rb_define_method(cThreadGroup, "list", (VALUE(*)())thgroup_list, 0);
    rb_define_method(cThreadGroup, "add", (VALUE(*)())thgroup_add, 1);
    rb_define_method(cThreadGroup, "enclose", (VALUE(*)())thgroup_enclose, 0);
    rb_define_method(cThreadGroup, "enclosed?", (VALUE(*)())thgroup_enclosed_p, 0);
    thgroup_default = rb_obj_alloc(cThreadGroup);
    rb_define_const(cThreadGroup, "Default", thgroup_default);
    rb_gc_register_address(&thgroup_default);

    /* a thread principal ganha o seu objeto */
    rb13_main_th->group = thgroup_default;
    thread_wrap(rb13_main_th, 1);

    rb13_cMutex = rb_define_class_under(rb_cThread, "Mutex", rb_cObject);
    rb_define_const(rb_cObject, "Mutex", rb13_cMutex);
    rb_define_alloc_func(rb13_cMutex, mutex_alloc);
    rb_define_method(rb13_cMutex, "lock", (VALUE(*)())mutex_lock_m, 0);
    rb_define_method(rb13_cMutex, "unlock", (VALUE(*)())mutex_unlock_m, 0);
    rb_define_method(rb13_cMutex, "try_lock", (VALUE(*)())mutex_trylock_m, 0);
    rb_define_method(rb13_cMutex, "locked?", (VALUE(*)())mutex_locked_m, 0);
    rb_define_method(rb13_cMutex, "owned?", (VALUE(*)())mutex_owned_p, 0);
    rb_define_method(rb13_cMutex, "sleep", (VALUE(*)())mutex_sleep_m, -1);
    rb_define_method(rb13_cMutex, "synchronize", (VALUE(*)())mutex_synchronize_m, 0);

    rb13_cCondVar = rb_define_class_under(rb_cThread, "ConditionVariable", rb_cObject);
    rb_define_const(rb_cObject, "ConditionVariable", rb13_cCondVar);
    rb_define_alloc_func(rb13_cCondVar, cv_alloc);
    rb_define_method(rb13_cCondVar, "wait", (VALUE(*)())cv_wait, -1);
    rb_define_method(rb13_cCondVar, "signal", (VALUE(*)())cv_signal, 0);
    rb_define_method(rb13_cCondVar, "broadcast", (VALUE(*)())cv_broadcast, 0);
    rb_define_method(rb13_cCondVar, "marshal_dump", (VALUE(*)())no_marshal, 0);

    rb13_cQueue = rb_define_class_under(rb_cThread, "Queue", rb_cObject);
    rb_define_const(rb_cObject, "Queue", rb13_cQueue);
    rb_define_alloc_func(rb13_cQueue, queue_alloc);
    rb_define_method(rb13_cQueue, "initialize", (VALUE(*)())queue_initialize, -1);
    rb_define_method(rb13_cQueue, "push", (VALUE(*)())queue_push, 1);
    rb_define_method(rb13_cQueue, "<<", (VALUE(*)())queue_push, 1);
    rb_define_method(rb13_cQueue, "enq", (VALUE(*)())queue_push, 1);
    rb_define_method(rb13_cQueue, "pop", (VALUE(*)())queue_pop, -1);
    rb_define_method(rb13_cQueue, "shift", (VALUE(*)())queue_pop, -1);
    rb_define_method(rb13_cQueue, "deq", (VALUE(*)())queue_pop, -1);
    rb_define_method(rb13_cQueue, "close", (VALUE(*)())queue_close, 0);
    rb_define_method(rb13_cQueue, "closed?", (VALUE(*)())queue_closed_p, 0);
    rb_define_method(rb13_cQueue, "empty?", (VALUE(*)())queue_empty_p, 0);
    rb_define_method(rb13_cQueue, "clear", (VALUE(*)())queue_clear, 0);
    rb_define_method(rb13_cQueue, "length", (VALUE(*)())queue_length, 0);
    rb_define_method(rb13_cQueue, "size", (VALUE(*)())queue_length, 0);
    rb_define_method(rb13_cQueue, "num_waiting", (VALUE(*)())queue_num_waiting, 0);
    rb_define_method(rb13_cQueue, "marshal_dump", (VALUE(*)())no_marshal, 0);
    cSizedQueue = rb_define_class_under(rb_cThread, "SizedQueue", rb13_cQueue);
    rb_define_const(rb_cObject, "SizedQueue", cSizedQueue);
    rb_define_method(cSizedQueue, "initialize", (VALUE(*)())szq_initialize, 1);
    rb_define_method(cSizedQueue, "max", (VALUE(*)())szq_max, 0);
    rb_define_method(cSizedQueue, "max=", (VALUE(*)())szq_set_max, 1);
    rb_define_method(cSizedQueue, "push", (VALUE(*)())szq_push, -1);
    rb_define_method(cSizedQueue, "<<", (VALUE(*)())szq_push, -1);
    rb_define_method(cSizedQueue, "enq", (VALUE(*)())szq_push, -1);

    rb13_cFiber = rb_define_class("Fiber", rb_cObject);
    rb_define_alloc_func(rb13_cFiber, fiber_alloc);
    rb_define_method(rb13_cFiber, "initialize", (VALUE(*)())fiber_initialize, 0);
    rb_define_method(rb13_cFiber, "resume", (VALUE(*)())fiber_resume_m, -1);
    rb_define_method(rb13_cFiber, "transfer", (VALUE(*)())fiber_transfer, -1);
    rb_define_method(rb13_cFiber, "alive?", (VALUE(*)())fiber_alive_m, 0);
    rb_define_method(rb13_cFiber, "inspect", (VALUE(*)())fiber_inspect, 0);
    rb_define_method(rb13_cFiber, "to_s", (VALUE(*)())fiber_inspect, 0);
    rb_define_singleton_method(rb13_cFiber, "yield", (VALUE(*)())fiber_s_yield, -1);
    rb_define_singleton_method(rb13_cFiber, "current", (VALUE(*)())fiber_s_current, 0);

    rb_define_global_function("sleep", (VALUE(*)())f_sleep, -1);

    VALUE mSignal = rb_define_module("Signal");
    rb_define_module_function(mSignal, "trap", (VALUE(*)())sig_trap, -1);
    rb_define_module_function(mSignal, "list", (VALUE(*)())sig_list, 0);
    rb_define_module_function(mSignal, "signame", (VALUE(*)())sig_signame, 1);
    rb_define_global_function("trap", (VALUE(*)())sig_trap, -1);
    rb_define_method(rb_eSignal, "initialize", (VALUE(*)())sigexc_initialize, -1);
    rb_define_method(rb_eSignal, "signo", (VALUE(*)())sigexc_signo, 0);
    rb_define_method(rb_eSignal, "signm", (VALUE(*)())sigexc_alloc_init_exc, 0);
    rb_define_method(rb_eInterrupt, "initialize", (VALUE(*)())interrupt_initialize, -1);
    /* como o ruby: INT, HUP, TERM, QUIT, ALRM, USR1 e USR2 viram exceção na thread principal; PIPE é ignorado */
    static const int defsigs[] = {1, 2, 3, 14, 15, 30, 31};
    for (unsigned i = 0; i < sizeof defsigs / sizeof *defsigs; i++) {
        rb13_sighandler_t old = signal(defsigs[i], rb13_sighandler);
        if (old == RB13_SIG_IGN) { signal(defsigs[i], RB13_SIG_IGN); trap_cmd[defsigs[i]] = Qtrue; }
        else ruby_handled[defsigs[i]] = 1;
    }
    signal(13, RB13_SIG_IGN);
    trap_cmd[13] = Qtrue;

    cTracePoint = rb_define_class("TracePoint", rb_cObject);
    rb_undef_alloc_func(cTracePoint);
    rb_define_singleton_method(cTracePoint, "new", (VALUE(*)())tp_s_new, -1);
    rb_define_singleton_method(cTracePoint, "trace", (VALUE(*)())tp_s_trace, -1);
    rb_define_singleton_method(cTracePoint, "stat", (VALUE(*)())tp_s_stat, 0);
    rb_define_method(cTracePoint, "enable", (VALUE(*)())tp_enable, -1);
    rb_define_method(cTracePoint, "disable", (VALUE(*)())tp_disable, 0);
    rb_define_method(cTracePoint, "enabled?", (VALUE(*)())tp_enabled_m, 0);
    rb_define_method(cTracePoint, "event", (VALUE(*)())tp_event, 0);
    rb_define_method(cTracePoint, "lineno", (VALUE(*)())tp_lineno, 0);
    rb_define_method(cTracePoint, "path", (VALUE(*)())tp_path, 0);
    rb_define_method(cTracePoint, "method_id", (VALUE(*)())tp_method_id, 0);
    rb_define_method(cTracePoint, "callee_id", (VALUE(*)())tp_callee_id, 0);
    rb_define_method(cTracePoint, "defined_class", (VALUE(*)())tp_defined_class, 0);
    rb_define_method(cTracePoint, "binding", (VALUE(*)())tp_binding, 0);
    rb_define_method(cTracePoint, "self", (VALUE(*)())tp_self, 0);
    rb_define_method(cTracePoint, "return_value", (VALUE(*)())tp_return_value, 0);
    rb_define_method(cTracePoint, "raised_exception", (VALUE(*)())tp_raised_exception, 0);
    rb_define_method(cTracePoint, "inspect", (VALUE(*)())tp_inspect, 0);
}
