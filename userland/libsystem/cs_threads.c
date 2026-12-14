/*
 * mOS libSystem — Thread Manager do CarbonCore (CoreServices/Threads.h).
 * Como no Mac OS X, cada thread do Thread Manager é uma pthread, e as cooperativas revezam um "bastão": só a dona
 * do bastão roda; as outras esperam numa variável de condição até alguém ceder (YieldToAnyThread, YieldToThread,
 * SetThreadState para parar a si mesma, fim da thread). A thread da aplicação (kApplicationThreadID = 2) é a pthread
 * principal e começa com o bastão. As preemptivas (kPreemptiveThread) rodam soltas, sem bastão.
 * Escalonamento: por padrão, a próxima pronta depois da atual em ordem de criação; com SetThreadScheduler, a rotina
 * do aplicativo sugere quem roda. Seções críticas (ThreadBeginCritical) seguram o bastão: ceder vira no-op.
 * O pool de threads (CreateThreadPool, kUsePremadeThread) é contabilidade: a pthread nasce no NewThread.
 */
#include "sys.h"
#include "libc.h"

typedef short OSErr;
typedef u8 Boolean;
typedef u16 ThreadState;
typedef u32 ThreadStyle;
typedef u32 ThreadOptions;
typedef unsigned long ThreadID;
typedef void *ThreadTaskRef;
typedef long Size;
typedef unsigned long ByteCount;
typedef struct { u32 InfoRecSize; ThreadID CurrentThreadID, SuggestedThreadID, InterruptedCoopThreadID; } SchedulerInfoRec;
typedef void *(*ThreadEntryProcPtr)(void *threadParam);
typedef ThreadID (*ThreadSchedulerProcPtr)(SchedulerInfoRec *schedulerInfo);
typedef void (*ThreadSwitchProcPtr)(ThreadID threadBeingSwitched, void *switchProcParam);
typedef void (*ThreadTerminationProcPtr)(ThreadID threadTerminated, void *terminationProcParam);
typedef void (*DebuggerNewThreadProcPtr)(ThreadID threadCreated);
typedef void (*DebuggerDisposeThreadProcPtr)(ThreadID threadDeleted);
typedef ThreadID (*DebuggerThreadSchedulerProcPtr)(SchedulerInfoRec *schedulerInfo);

int pthread_create(unsigned long *t, const void *attr, void *(*fn)(void *), void *arg);
int pthread_detach(unsigned long t);
void pthread_exit(void *v) __attribute__((noreturn));
unsigned long pthread_self(void);
int pthread_main_np(void);
void *pthread_get_stackaddr_np(unsigned long t);
size_t pthread_get_stacksize_np(unsigned long t);
int pthread_attr_init(void *a);
int pthread_attr_setstacksize(void *a, size_t s);
int pthread_attr_destroy(void *a);
int pthread_mutex_init(void *m, const void *a);
int pthread_mutex_lock(void *m);
int pthread_mutex_unlock(void *m);
int pthread_cond_init(void *c, const void *a);
int pthread_cond_wait(void *c, void *m);
int pthread_cond_broadcast(void *c);

enum { noErr = 0, paramErr = -50, memFullErr = -108, threadBadAppContextErr = -616, threadTooManyReqsErr = -617,
       threadNotFoundErr = -618, threadProtocolErr = -619 };
enum { kReadyThreadState = 0, kStoppedThreadState = 1, kRunningThreadState = 2 };
enum { kCooperativeThread = 1, kPreemptiveThread = 2 };
enum { kNoThreadID = 0, kCurrentThreadID = 1, kApplicationThreadID = 2 };
enum { kNewSuspend = 1, kUsePremadeThread = 2, kCreateIfNeeded = 4, kFPUNotNeeded = 8, kExactMatchThread = 16 };
#define DEFAULT_STACK (512 * 1024)
#define MIN_STACK (16 * 1024)

typedef struct thr {
    struct thr *next;
    ThreadID id;
    ThreadStyle style;
    ThreadState state;
    unsigned long pt;                                  /* pthread dona */
    ThreadEntryProcPtr entry;
    void *param;
    ThreadSwitchProcPtr sw_in, sw_out;
    void *sw_in_p, *sw_out_p;
    ThreadTerminationProcPtr term;
    void *term_p;
    int die, started, dead;
} thr_t;

static u8 g_m[64], g_cv[48];
static volatile int g_init;
static thr_t g_app, *g_list;                           /* a lista começa na thread da aplicação */
static ThreadID g_next_id = 3, g_baton = kApplicationThreadID;
static int g_critical;
static ThreadSchedulerProcPtr g_sched;
static DebuggerNewThreadProcPtr g_dbg_new;
static DebuggerDisposeThreadProcPtr g_dbg_dispose;
static DebuggerThreadSchedulerProcPtr g_dbg_sched;
static int g_pool_coop, g_pool_pre;
static Size g_pool_coop_stack, g_pool_pre_stack;
static u8 g_task;                                      /* ThreadTaskRef do processo */

static void lk(void) {
    if (!__atomic_load_n(&g_init, __ATOMIC_ACQUIRE)) {
        static volatile int once;
        if (!__atomic_exchange_n(&once, 1, __ATOMIC_SEQ_CST)) {
            pthread_mutex_init(g_m, 0); pthread_cond_init(g_cv, 0);
            g_app.id = kApplicationThreadID; g_app.style = kCooperativeThread; g_app.state = kRunningThreadState;
            g_app.started = 1;
            g_list = &g_app;
            __atomic_store_n(&g_init, 1, __ATOMIC_RELEASE);
        } else while (!__atomic_load_n(&g_init, __ATOMIC_ACQUIRE)) { }
    }
    pthread_mutex_lock(g_m);
    /* a thread principal vira a da aplicação na primeira chamada que vier dela */
    if (!g_app.pt && pthread_main_np()) g_app.pt = pthread_self();
}
static void ulk(void) { pthread_mutex_unlock(g_m); }
static thr_t *by_id(ThreadID id) { for (thr_t *t = g_list; t; t = t->next) if (t->id == id && !t->dead) return t; return 0; }
static thr_t *self_thr(void) {
    unsigned long me = pthread_self();
    for (thr_t *t = g_list; t; t = t->next) if (!t->dead && t->pt == me) return t;
    return 0;
}
static thr_t *resolve(ThreadID id) {
    if (id == kCurrentThreadID) return self_thr();
    return by_id(id);
}
/* próxima cooperativa pronta depois de cur (em volta da lista), consultando a rotina do aplicativo */
static thr_t *pick(thr_t *cur, ThreadID suggested) {
    thr_t *s = suggested > kCurrentThreadID ? by_id(suggested) : 0;
    if (s && (s->style & kPreemptiveThread || s->state != kReadyThreadState)) s = 0;
    if (g_sched || g_dbg_sched) {
        SchedulerInfoRec info = {sizeof info, cur ? cur->id : kNoThreadID, s ? s->id : kNoThreadID, kNoThreadID};
        ThreadID r = kNoThreadID;
        if (g_dbg_sched) r = g_dbg_sched(&info);
        if (r == kNoThreadID && g_sched) r = g_sched(&info);
        thr_t *c = r > kCurrentThreadID ? by_id(r) : 0;
        if (c && !(c->style & kPreemptiveThread) && c->state == kReadyThreadState) return c;
    }
    if (s) return s;
    thr_t *start = cur && cur->next ? cur->next : g_list;
    for (thr_t *t = start;;) {
        if (t != cur && !t->dead && !(t->style & kPreemptiveThread) && t->state == kReadyThreadState) return t;
        t = t->next ? t->next : g_list;
        if (t == start) break;
    }
    return 0;
}
/* passa o bastão de cur para nx; com wait, espera ele voltar (com o lock tomado) */
static void hand(thr_t *cur, thr_t *nx, int wait) {
    if (cur && cur->sw_out) { ThreadSwitchProcPtr p = cur->sw_out; void *a = cur->sw_out_p; ulk(); p(cur->id, a); lk(); }
    if (cur && cur->state == kRunningThreadState) cur->state = kReadyThreadState;
    nx->state = kRunningThreadState;
    g_baton = nx->id;
    pthread_cond_broadcast(g_cv);
    if (!wait || !cur) return;
    while (g_baton != cur->id && !cur->die) pthread_cond_wait(g_cv, g_m);
}
static void after_wake(thr_t *me) {
    me->state = kRunningThreadState;
    if (me->sw_in) { ThreadSwitchProcPtr p = me->sw_in; void *a = me->sw_in_p; ulk(); p(me->id, a); lk(); }
}
/* tira a thread da lista (chamado com o lock); a memória fica, pois alguém pode ainda ler o registro */
static void finish(thr_t *t) {
    t->dead = 1;
    t->state = kStoppedThreadState;
    if (g_dbg_dispose) { DebuggerDisposeThreadProcPtr p = g_dbg_dispose; ulk(); p(t->id); lk(); }
}
static void exit_self(thr_t *me) __attribute__((noreturn));
static void exit_self(thr_t *me) {
    if (me->term) { ThreadTerminationProcPtr p = me->term; void *a = me->term_p; ulk(); p(me->id, a); lk(); }
    int had_baton = g_baton == me->id;
    finish(me);
    if (had_baton) {
        thr_t *nx = pick(me, kNoThreadID);
        if (!nx) nx = &g_app;                                   /* a aplicação volta mesmo parada: alguém tem de rodar */
        if (nx->state == kStoppedThreadState && nx == &g_app) nx->state = kReadyThreadState;
        g_critical = 0;
        hand(0, nx, 0);
    }
    ulk();
    pthread_exit(0);
}
static void *trampoline(void *arg) {
    thr_t *me = arg;
    lk();
    me->pt = pthread_self();
    me->started = 1;
    if (!(me->style & kPreemptiveThread)) {
        while (g_baton != me->id && !me->die) pthread_cond_wait(g_cv, g_m);
        if (me->die) { ulk(); return 0; }                     /* descartada antes de rodar */
        after_wake(me);
    } else me->state = kRunningThreadState;
    ulk();
    me->entry(me->param);
    lk();
    exit_self(me);
}

/* ---- UPPs: no Mac OS X 64 bits são os próprios ponteiros de função */
ThreadEntryProcPtr NewThreadEntryUPP(ThreadEntryProcPtr r) { return r; }
ThreadSchedulerProcPtr NewThreadSchedulerUPP(ThreadSchedulerProcPtr r) { return r; }
ThreadSwitchProcPtr NewThreadSwitchUPP(ThreadSwitchProcPtr r) { return r; }
ThreadTerminationProcPtr NewThreadTerminationUPP(ThreadTerminationProcPtr r) { return r; }
DebuggerNewThreadProcPtr NewDebuggerNewThreadUPP(DebuggerNewThreadProcPtr r) { return r; }
DebuggerDisposeThreadProcPtr NewDebuggerDisposeThreadUPP(DebuggerDisposeThreadProcPtr r) { return r; }
DebuggerThreadSchedulerProcPtr NewDebuggerThreadSchedulerUPP(DebuggerThreadSchedulerProcPtr r) { return r; }
void DisposeThreadEntryUPP(ThreadEntryProcPtr u) { (void)u; }
void DisposeThreadSchedulerUPP(ThreadSchedulerProcPtr u) { (void)u; }
void DisposeThreadSwitchUPP(ThreadSwitchProcPtr u) { (void)u; }
void DisposeThreadTerminationUPP(ThreadTerminationProcPtr u) { (void)u; }
void DisposeDebuggerNewThreadUPP(DebuggerNewThreadProcPtr u) { (void)u; }
void DisposeDebuggerDisposeThreadUPP(DebuggerDisposeThreadProcPtr u) { (void)u; }
void DisposeDebuggerThreadSchedulerUPP(DebuggerThreadSchedulerProcPtr u) { (void)u; }
void *InvokeThreadEntryUPP(void *threadParam, ThreadEntryProcPtr u) { return u ? u(threadParam) : 0; }
ThreadID InvokeThreadSchedulerUPP(SchedulerInfoRec *i, ThreadSchedulerProcPtr u) { return u ? u(i) : kNoThreadID; }
void InvokeThreadSwitchUPP(ThreadID t, void *p, ThreadSwitchProcPtr u) { if (u) u(t, p); }
void InvokeThreadTerminationUPP(ThreadID t, void *p, ThreadTerminationProcPtr u) { if (u) u(t, p); }
void InvokeDebuggerNewThreadUPP(ThreadID t, DebuggerNewThreadProcPtr u) { if (u) u(t); }
void InvokeDebuggerDisposeThreadUPP(ThreadID t, DebuggerDisposeThreadProcPtr u) { if (u) u(t); }
ThreadID InvokeDebuggerThreadSchedulerUPP(SchedulerInfoRec *i, DebuggerThreadSchedulerProcPtr u) { return u ? u(i) : kNoThreadID; }

/* ---- criação e pool */
OSErr GetDefaultThreadStackSize(ThreadStyle threadStyle, Size *stackSize) {
    if (!stackSize || !(threadStyle & (kCooperativeThread | kPreemptiveThread))) return paramErr;
    *stackSize = DEFAULT_STACK;
    return noErr;
}
OSErr CreateThreadPool(ThreadStyle threadStyle, i16 numToCreate, Size stackSize) {
    if (numToCreate < 0 || !(threadStyle & (kCooperativeThread | kPreemptiveThread))) return paramErr;
    lk();
    if (threadStyle & kPreemptiveThread) { g_pool_pre += numToCreate; if (stackSize > g_pool_pre_stack) g_pool_pre_stack = stackSize; }
    else { g_pool_coop += numToCreate; if (stackSize > g_pool_coop_stack) g_pool_coop_stack = stackSize; }
    ulk();
    return noErr;
}
OSErr GetFreeThreadCount(ThreadStyle threadStyle, i16 *freeCount) {
    if (!freeCount) return paramErr;
    lk();
    *freeCount = (i16)(threadStyle & kPreemptiveThread ? g_pool_pre : g_pool_coop);
    ulk();
    return noErr;
}
OSErr GetSpecificFreeThreadCount(ThreadStyle threadStyle, Size stackSize, i16 *freeCount) {
    if (!freeCount) return paramErr;
    lk();
    int pre = (threadStyle & kPreemptiveThread) != 0;
    Size have = pre ? g_pool_pre_stack : g_pool_coop_stack;
    *freeCount = (i16)((stackSize <= (have ? have : DEFAULT_STACK)) ? (pre ? g_pool_pre : g_pool_coop) : 0);
    ulk();
    return noErr;
}
OSErr NewThread(ThreadStyle threadStyle, ThreadEntryProcPtr threadEntry, void *threadParam, Size stackSize,
                ThreadOptions options, ThreadID *threadMade) {
    if (threadMade) *threadMade = kNoThreadID;
    if (!threadEntry || !(threadStyle & (kCooperativeThread | kPreemptiveThread))) return paramErr;
    lk();
    if (options & kUsePremadeThread) {
        int *pool = threadStyle & kPreemptiveThread ? &g_pool_pre : &g_pool_coop;
        Size have = threadStyle & kPreemptiveThread ? g_pool_pre_stack : g_pool_coop_stack;
        int fits = !(options & kExactMatchThread) || stackSize == 0 || stackSize == have;
        if (*pool > 0 && fits) (*pool)--;
        else if (!(options & kCreateIfNeeded)) { ulk(); return threadTooManyReqsErr; }
    }
    thr_t *t = calloc(1, sizeof *t);
    if (!t) { ulk(); return memFullErr; }
    t->id = g_next_id++;
    t->style = threadStyle & kPreemptiveThread ? kPreemptiveThread : kCooperativeThread;
    t->state = options & kNewSuspend ? kStoppedThreadState : kReadyThreadState;
    t->entry = threadEntry;
    t->param = threadParam;
    /* no fim da lista, para o rodízio seguir a ordem de criação */
    thr_t **pp = &g_list;
    while (*pp) pp = &(*pp)->next;
    *pp = t;
    u8 attr[64];
    pthread_attr_init(attr);
    size_t ss = stackSize <= 0 ? DEFAULT_STACK : (size_t)stackSize;
    if (ss < MIN_STACK) ss = MIN_STACK;
    pthread_attr_setstacksize(attr, (ss + 4095) & ~(size_t)4095);
    unsigned long pt;
    int r = pthread_create(&pt, attr, trampoline, t);
    pthread_attr_destroy(attr);
    if (r) { t->dead = 1; ulk(); return memFullErr; }
    pthread_detach(pt);
    ThreadID id = t->id;
    DebuggerNewThreadProcPtr dn = g_dbg_new;
    ulk();
    if (dn) dn(id);
    if (threadMade) *threadMade = id;
    return noErr;
}
OSErr DisposeThread(ThreadID threadToDump, void *threadResult, Boolean recycleThread) {
    (void)threadResult;
    lk();
    thr_t *t = resolve(threadToDump);
    if (!t) { ulk(); return threadNotFoundErr; }
    if (t == &g_app) { ulk(); return threadProtocolErr; }      /* a thread da aplicação não pode ser descartada */
    if (recycleThread) { if (t->style & kPreemptiveThread) g_pool_pre++; else g_pool_coop++; }
    if (t->pt == pthread_self()) exit_self(t);                  /* não volta */
    if (t->style & kPreemptiveThread && t->started) { ulk(); return threadProtocolErr; }   /* preemptiva rodando: só ela mesma sai */
    if (t->term) { ThreadTerminationProcPtr p = t->term; void *a = t->term_p; ulk(); p(t->id, a); lk(); }
    t->die = 1;                                                 /* a pthread, parada esperando o bastão, vê o die e sai */
    finish(t);
    pthread_cond_broadcast(g_cv);
    ulk();
    return noErr;
}

/* ---- ceder o processador */
static OSErr yield_to(ThreadID suggested, int any) {
    lk();
    thr_t *me = self_thr();
    if (!me) { ulk(); return threadProtocolErr; }
    if (me->style & kPreemptiveThread) { ulk(); return noErr; }
    if (g_critical) { ulk(); return noErr; }
    thr_t *nx;
    if (any) nx = pick(me, kNoThreadID);
    else {
        nx = by_id(suggested);
        if (!nx) { ulk(); return threadNotFoundErr; }
        if (nx == me) { ulk(); return noErr; }
        if (nx->style & kPreemptiveThread || nx->state != kReadyThreadState) { ulk(); return threadProtocolErr; }
    }
    if (!nx) { ulk(); return noErr; }
    hand(me, nx, 1);
    if (me->die) { ulk(); pthread_exit(0); }
    after_wake(me);
    ulk();
    return noErr;
}
OSErr YieldToAnyThread(void) { return yield_to(kNoThreadID, 1); }
OSErr YieldToThread(ThreadID suggestedThread) { return yield_to(suggestedThread, 0); }
OSErr GetCurrentThread(ThreadID *currentThreadID) {
    if (!currentThreadID) return paramErr;
    lk();
    thr_t *me = self_thr();
    *currentThreadID = me ? me->id : kNoThreadID;
    ulk();
    return me ? noErr : threadProtocolErr;
}
OSErr GetThreadState(ThreadID threadToGet, ThreadState *threadState) {
    if (!threadState) return paramErr;
    lk();
    thr_t *t = resolve(threadToGet);
    if (t) *threadState = t->state;
    ulk();
    return t ? noErr : threadNotFoundErr;
}
static OSErr set_state(ThreadID threadToSet, ThreadState newState, ThreadID suggestedThread, int end_critical) {
    if (newState > kRunningThreadState) return paramErr;
    lk();
    if (end_critical && g_critical > 0) g_critical--;
    thr_t *t = resolve(threadToSet);
    if (!t) { ulk(); return threadNotFoundErr; }
    thr_t *me = self_thr();
    if (t == me) {
        if (newState == kStoppedThreadState && !(me->style & kPreemptiveThread)) {
            me->state = kStoppedThreadState;
            thr_t *nx = pick(me, suggestedThread);
            if (!nx) { me->state = kRunningThreadState; ulk(); return threadProtocolErr; }   /* ninguém para rodar */
            g_critical = 0;
            if (me->sw_out) { ThreadSwitchProcPtr p = me->sw_out; void *a = me->sw_out_p; ulk(); p(me->id, a); lk(); }
            nx->state = kRunningThreadState;
            g_baton = nx->id;
            pthread_cond_broadcast(g_cv);
            /* parada: espera alguém a pôr pronta e lhe passar o bastão */
            while (g_baton != me->id && !me->die) pthread_cond_wait(g_cv, g_m);
            if (me->die) { ulk(); pthread_exit(0); }
            after_wake(me);
        }
        ulk();
        return noErr;
    }
    if (t->dead) { ulk(); return threadNotFoundErr; }
    if (newState == kRunningThreadState) {
        /* roda já: precisa ser cooperativa e o chamador ceder */
        if (t->style & kPreemptiveThread || !me || me->style & kPreemptiveThread) { ulk(); return threadProtocolErr; }
        t->state = kReadyThreadState;
        if (g_critical) { ulk(); return noErr; }
        hand(me, t, 1);
        if (me->die) { ulk(); pthread_exit(0); }
        after_wake(me);
    } else if (t->state != kRunningThreadState) t->state = newState;
    else { ulk(); return threadProtocolErr; }                  /* outra que está rodando (preemptiva) */
    ulk();
    return noErr;
}
OSErr SetThreadState(ThreadID threadToSet, ThreadState newState, ThreadID suggestedThread) { return set_state(threadToSet, newState, suggestedThread, 0); }
OSErr SetThreadStateEndCritical(ThreadID threadToSet, ThreadState newState, ThreadID suggestedThread) { return set_state(threadToSet, newState, suggestedThread, 1); }
OSErr ThreadBeginCritical(void) { lk(); g_critical++; ulk(); return noErr; }
OSErr ThreadEndCritical(void) {
    lk();
    OSErr e = g_critical > 0 ? noErr : threadProtocolErr;
    if (g_critical > 0) g_critical--;
    ulk();
    return e;
}

/* ---- rotinas do aplicativo */
OSErr SetThreadScheduler(ThreadSchedulerProcPtr threadScheduler) { lk(); g_sched = threadScheduler; ulk(); return noErr; }
OSErr SetThreadSwitcher(ThreadID thread, ThreadSwitchProcPtr threadSwitcher, void *switchProcParam, Boolean inOrOut) {
    lk();
    thr_t *t = resolve(thread);
    if (t) {
        if (inOrOut) { t->sw_in = threadSwitcher; t->sw_in_p = switchProcParam; }
        else { t->sw_out = threadSwitcher; t->sw_out_p = switchProcParam; }
    }
    ulk();
    return t ? noErr : threadNotFoundErr;
}
OSErr SetThreadTerminator(ThreadID thread, ThreadTerminationProcPtr threadTerminator, void *terminationProcParam) {
    lk();
    thr_t *t = resolve(thread);
    if (t) { t->term = threadTerminator; t->term_p = terminationProcParam; }
    ulk();
    return t ? noErr : threadNotFoundErr;
}
OSErr SetDebuggerNotificationProcs(DebuggerNewThreadProcPtr notifyNewThread, DebuggerDisposeThreadProcPtr notifyDisposeThread,
                                   DebuggerThreadSchedulerProcPtr notifyThreadScheduler) {
    lk();
    g_dbg_new = notifyNewThread; g_dbg_dispose = notifyDisposeThread; g_dbg_sched = notifyThreadScheduler;
    ulk();
    return noErr;
}

/* ---- pilha e contexto */
OSErr ThreadCurrentStackSpace(ThreadID thread, ByteCount *freeStack) {
    if (!freeStack) return paramErr;
    lk();
    thr_t *t = resolve(thread);
    unsigned long pt = t ? t->pt : 0;
    int is_me = t && pt == pthread_self();
    ulk();
    if (!t || !pt) return threadNotFoundErr;
    /* a pilha cresce para baixo a partir de stackaddr; só a da própria thread dá para medir pelo ponteiro atual */
    char *top = pthread_get_stackaddr_np(pt);
    size_t sz = pthread_get_stacksize_np(pt);
    if (is_me) {
        char here;
        char *sp = &here;
        *freeStack = sp > top - sz && sp <= top ? (ByteCount)(sp - (top - sz)) : 0;
    } else *freeStack = sz;                                     /* parada no bastão: quase toda livre */
    return noErr;
}
OSErr GetThreadCurrentTaskRef(ThreadTaskRef *threadTRef) {
    if (!threadTRef) return paramErr;
    *threadTRef = &g_task;
    return noErr;
}
OSErr GetThreadStateGivenTaskRef(ThreadTaskRef threadTRef, ThreadID threadToGet, ThreadState *threadState) {
    if (threadTRef != &g_task) return threadBadAppContextErr;
    return GetThreadState(threadToGet, threadState);
}
/* para ser chamada de fora do contexto (interrupção, outra tarefa): só põe a thread parada em pronta */
OSErr SetThreadReadyGivenTaskRef(ThreadTaskRef threadTRef, ThreadID threadToSet) {
    if (threadTRef != &g_task) return threadBadAppContextErr;
    lk();
    thr_t *t = by_id(threadToSet);
    OSErr e = !t ? threadNotFoundErr : t->state != kStoppedThreadState ? threadProtocolErr : noErr;
    if (!e) t->state = kReadyThreadState;
    ulk();
    return e;
}
