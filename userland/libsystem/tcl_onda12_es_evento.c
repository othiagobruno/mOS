/*
 * mOS libSystem — Tcl.framework (Tcl 8.5), notifier e laço de eventos (onda 12): fila de eventos por thread
 * (Tcl_QueueEvent / Tcl_ThreadQueueEvent), fontes de eventos, temporizadores, tarefas ociosas, handlers de
 * descritor sobre o poll() do libSystem, despertar por pipe (Tcl_AlertNotifier), Tcl_SetNotifier e o relógio
 * trocável (Tcl_SetTimeProc). Código original do mOS (MIT).
 */
#include "tcl_onda12.h"
#ifndef FD_CLOEXEC
#define FD_CLOEXEC 1
#endif

int Tcl_AsyncReady(void);                            /* tcl_onda12_fs.c */
int Tcl_AsyncInvoke(Tcl_Interp *interp, int code);

typedef struct Fonte { Tcl_EventSetupProc *setup; Tcl_EventCheckProc *check; ClientData cd; struct Fonte *prox; } Fonte;
typedef struct Temp { long id; Tcl_Time quando; Tcl_TimerProc *proc; ClientData cd; int geracao; struct Temp *prox; } Temp;
typedef struct Ocioso { Tcl_IdleProc *proc; ClientData cd; int geracao; struct Ocioso *prox; } Ocioso;
typedef struct ArqH { int fd, mask, pronto; Tcl_FileProc *proc; ClientData cd; struct ArqH *prox; } ArqH;
typedef struct { Tcl_Event ev; int fd; } EvArq;

typedef struct EstThr {
    pthread_t thr;
    pthread_mutex_t mfila;                            /* fila de eventos (outras threads enfileiram) */
    Tcl_Event *cabeca, *cauda, *marca;
    Fonte *fontes;
    Temp *temps;
    int gerTemp;
    int tempEnfileirado;
    Ocioso *ociosos;
    int gerOcioso;
    ArqH *arqs;
    Tcl_Time bloqueio;
    int bloqueioDef;
    int modo;                                         /* TCL_SERVICE_NONE / ALL */
    int servindo;
    int pipe[2];
    int inicializado;
    Tcl_Time timer;                                   /* Tcl_SetTimer */
    int timerDef;
    struct EstThr *prox;
} EstThr;

static pthread_mutex_t g_mthr = PTHREAD_MUTEX_INITIALIZER;
static EstThr *g_thrs;
static pthread_key_t g_chave;
static pthread_once_t g_uma = PTHREAD_ONCE_INIT;
static long g_prox_temp = 1;

static void est_fim(void *p) {
    EstThr *t = p;
    pthread_mutex_lock(&g_mthr);
    for (EstThr **pp = &g_thrs; *pp; pp = &(*pp)->prox) if (*pp == t) { *pp = t->prox; break; }
    pthread_mutex_unlock(&g_mthr);
    if (t->pipe[0] > 0) { close(t->pipe[0]); close(t->pipe[1]); }
    for (Tcl_Event *e = t->cabeca; e;) { Tcl_Event *n = e->nextPtr; Tcl_Free((char *)e); e = n; }
    for (Temp *x = t->temps; x;) { Temp *n = x->prox; free(x); x = n; }
    for (Ocioso *x = t->ociosos; x;) { Ocioso *n = x->prox; free(x); x = n; }
    for (ArqH *x = t->arqs; x;) { ArqH *n = x->prox; free(x); x = n; }
    for (Fonte *x = t->fontes; x;) { Fonte *n = x->prox; free(x); x = n; }
    free(t);
}
static void cria_chave(void) { pthread_key_create(&g_chave, est_fim); }

static void abre_pipe(EstThr *t) {
    if (t->pipe[0] > 0) return;
    int p[2];
    if (pipe(p) == 0) {
        fcntl(p[0], F_SETFL, O_NONBLOCK); fcntl(p[1], F_SETFL, O_NONBLOCK);
        fcntl(p[0], F_SETFD, FD_CLOEXEC); fcntl(p[1], F_SETFD, FD_CLOEXEC);
        t->pipe[0] = p[0]; t->pipe[1] = p[1];
    }
}

static EstThr *est(void) {
    pthread_once(&g_uma, cria_chave);
    EstThr *t = pthread_getspecific(g_chave);
    if (t) return t;
    t = calloc(1, sizeof *t);
    if (!t) Tcl_Panic("notifier: sem memória");
    t->thr = pthread_self();
    pthread_mutex_init(&t->mfila, 0);
    t->modo = TCL_SERVICE_NONE;
    t->pipe[0] = t->pipe[1] = -1;
    pthread_setspecific(g_chave, t);
    pthread_mutex_lock(&g_mthr);
    t->prox = g_thrs; g_thrs = t;
    pthread_mutex_unlock(&g_mthr);
    return t;
}
static EstThr *est_de(Tcl_ThreadId id) {              /* chamada com g_mthr travado */
    for (EstThr *t = g_thrs; t; t = t->prox) if ((void *)t->thr == (void *)id) return t;
    return 0;
}

/* ---------------------------------------------------------------- relógio */
static void hora_padrao(Tcl_Time *t, ClientData cd) { (void)cd; Tcl_GetTime(t); }
static void escala_padrao(Tcl_Time *t, ClientData cd) { (void)t; (void)cd; }
static Tcl_GetTimeProc *g_hora = hora_padrao;
static Tcl_ScaleTimeProc *g_escala = escala_padrao;
static ClientData g_hora_cd;
void Tcl_SetTimeProc(Tcl_GetTimeProc *g, Tcl_ScaleTimeProc *s, ClientData cd) {
    g_hora = g ? g : hora_padrao; g_escala = s ? s : escala_padrao; g_hora_cd = cd;
}
void Tcl_QueryTimeProc(Tcl_GetTimeProc **g, Tcl_ScaleTimeProc **s, ClientData *cd) {
    if (g) *g = g_hora;
    if (s) *s = g_escala;
    if (cd) *cd = g_hora_cd;
}
void mos_tcl12e_agora(Tcl_Time *t) { g_hora(t, g_hora_cd); }
static long ms_ate(const Tcl_Time *a, const Tcl_Time *b) { return (b->sec - a->sec) * 1000 + (b->usec - a->usec) / 1000; }
static int antes(const Tcl_Time *a, const Tcl_Time *b) { return a->sec < b->sec || (a->sec == b->sec && a->usec <= b->usec); }

/* ---------------------------------------------------------------- notifier trocável */
static Tcl_NotifierProcs g_not;                       /* campos NULL = notifier padrão */
void Tcl_SetNotifier(Tcl_NotifierProcs *p) { if (p) g_not = *p; else memset(&g_not, 0, sizeof g_not); }

ClientData Tcl_InitNotifier(void) {
    if (g_not.initNotifierProc) return g_not.initNotifierProc();
    EstThr *t = est();
    abre_pipe(t);
    t->inicializado = 1;
    return t;
}
void Tcl_FinalizeNotifier(ClientData cd) {
    if (g_not.finalizeNotifierProc) { g_not.finalizeNotifierProc(cd); return; }
    EstThr *t = cd ? cd : est();
    if (t->pipe[0] > 0) { close(t->pipe[0]); close(t->pipe[1]); t->pipe[0] = t->pipe[1] = -1; }
    t->inicializado = 0;
}
void Tcl_AlertNotifier(ClientData cd) {
    if (g_not.alertNotifierProc) { g_not.alertNotifierProc(cd); return; }
    EstThr *t = cd;
    if (t && t->pipe[1] > 0) { char b = 1; ssize_t k = write(t->pipe[1], &b, 1); (void)k; }
}
void Tcl_ServiceModeHook(int modo) {
    if (g_not.serviceModeHookProc) { g_not.serviceModeHookProc(modo); return; }
    if (modo == TCL_SERVICE_ALL) Tcl_AlertNotifier(est());   /* quem espera no poll reavalia a fila */
}
void Tcl_SetTimer(Tcl_Time *tp) {
    if (g_not.setTimerProc) { g_not.setTimerProc(tp); return; }
    EstThr *t = est();
    if (tp) { t->timer = *tp; t->timerDef = 1; } else t->timerDef = 0;
}

void Tcl_CreateFileHandler(int fd, int mask, Tcl_FileProc *proc, ClientData cd) {
    if (g_not.createFileHandlerProc) { g_not.createFileHandlerProc(fd, mask, proc, cd); return; }
    EstThr *t = est();
    ArqH *h;
    for (h = t->arqs; h; h = h->prox) if (h->fd == fd) break;
    if (!h) { h = calloc(1, sizeof *h); if (!h) return; h->fd = fd; h->prox = t->arqs; t->arqs = h; }
    h->mask = mask; h->proc = proc; h->cd = cd; h->pronto = 0;
}
void Tcl_DeleteFileHandler(int fd) {
    if (g_not.deleteFileHandlerProc) { g_not.deleteFileHandlerProc(fd); return; }
    EstThr *t = est();
    for (ArqH **pp = &t->arqs; *pp; pp = &(*pp)->prox)
        if ((*pp)->fd == fd) { ArqH *h = *pp; *pp = h->prox; free(h); return; }
}

static int ev_arq(Tcl_Event *ev, int fl) {
    if (!(fl & TCL_FILE_EVENTS)) return 0;
    EvArq *e = (EvArq *)ev;
    EstThr *t = est();
    for (ArqH *h = t->arqs; h; h = h->prox) {
        if (h->fd != e->fd) continue;
        int m = h->pronto & h->mask;
        h->pronto = 0;
        if (m && h->proc) h->proc(h->cd, m);
        break;
    }
    return 1;
}

int Tcl_WaitForEvent(Tcl_Time *tp) {
    if (g_not.waitForEventProc) return g_not.waitForEventProc(tp);
    EstThr *t = est();
    abre_pipe(t);
    int n = 1;
    for (ArqH *h = t->arqs; h; h = h->prox) n++;
    struct pollfd fds[n > 64 ? 64 : n];
    int k = 0;
    fds[k].fd = t->pipe[0]; fds[k].events = POLLIN; fds[k].revents = 0; k++;
    for (ArqH *h = t->arqs; h && k < 64; h = h->prox) {
        fds[k].fd = h->fd; fds[k].revents = 0;
        fds[k].events = (short)(((h->mask & TCL_READABLE) ? POLLIN : 0) | ((h->mask & TCL_WRITABLE) ? POLLOUT : 0) |
                                ((h->mask & TCL_EXCEPTION) ? POLLPRI : 0));
        k++;
    }
    if (!tp && !t->timerDef && !t->arqs) {           /* sem descritor nem prazo: só outra thread acordaria */
        pthread_mutex_lock(&g_mthr);
        int sozinha = g_thrs && !g_thrs->prox;
        pthread_mutex_unlock(&g_mthr);
        if (sozinha) return -1;
    }
    int ms = -1;
    if (tp) ms = (int)(tp->sec * 1000 + (tp->usec + 999) / 1000);
    else if (t->timerDef) ms = (int)(t->timer.sec * 1000 + (t->timer.usec + 999) / 1000);
    if (ms < -1) ms = 0;
    int r = poll(fds, (nfds_t)k, ms);
    if (r < 0) return *__error() == EINTR ? 0 : -1;
    if (fds[0].revents & POLLIN) { char b[64]; while (read(t->pipe[0], b, sizeof b) > 0) {} }
    int i = 1;
    for (ArqH *h = t->arqs; h && i < k; h = h->prox, i++) {
        int m = 0, re = fds[i].revents;
        if (re & (POLLIN | POLLHUP | POLLERR | POLLNVAL)) m |= TCL_READABLE;
        if (re & (POLLOUT | POLLERR | POLLHUP)) m |= TCL_WRITABLE;
        if (re & POLLPRI) m |= TCL_EXCEPTION;
        m &= h->mask;
        if (!m) continue;
        if (!h->pronto) {
            EvArq *e = (EvArq *)Tcl_Alloc(sizeof *e);
            e->ev.proc = ev_arq; e->fd = h->fd;
            Tcl_QueueEvent(&e->ev, TCL_QUEUE_TAIL);
        }
        h->pronto |= m;
    }
    return r > 0 ? 1 : 0;
}

/* ---------------------------------------------------------------- fila de eventos */
static void enfileira(EstThr *t, Tcl_Event *ev, Tcl_QueuePosition pos) {
    pthread_mutex_lock(&t->mfila);
    ev->nextPtr = 0;
    if (pos == TCL_QUEUE_TAIL) {
        if (t->cauda) t->cauda->nextPtr = ev; else t->cabeca = ev;
        t->cauda = ev;
    } else if (pos == TCL_QUEUE_HEAD) {
        ev->nextPtr = t->cabeca;
        if (!t->cabeca) t->cauda = ev;
        t->cabeca = ev;
    } else {                                          /* MARK: depois da última marca, à frente dos outros */
        if (!t->marca) { ev->nextPtr = t->cabeca; t->cabeca = ev; }
        else { ev->nextPtr = t->marca->nextPtr; t->marca->nextPtr = ev; }
        t->marca = ev;
        if (!ev->nextPtr) t->cauda = ev;
    }
    pthread_mutex_unlock(&t->mfila);
}
void Tcl_QueueEvent(Tcl_Event *ev, Tcl_QueuePosition pos) { if (ev) enfileira(est(), ev, pos); }
void Tcl_ThreadQueueEvent(Tcl_ThreadId id, Tcl_Event *ev, Tcl_QueuePosition pos) {
    if (!ev) return;
    pthread_mutex_lock(&g_mthr);
    EstThr *t = est_de(id);
    if (t) enfileira(t, ev, pos);
    pthread_mutex_unlock(&g_mthr);
    if (!t) Tcl_Free((char *)ev);                     /* a thread já não existe: o evento some, como no Tcl */
}
void Tcl_ThreadAlert(Tcl_ThreadId id) {
    pthread_mutex_lock(&g_mthr);
    EstThr *t = est_de(id);
    if (t) Tcl_AlertNotifier(t);
    pthread_mutex_unlock(&g_mthr);
}

static void tira(EstThr *t, Tcl_Event *ev) {          /* com mfila travado */
    Tcl_Event *ant = 0;
    for (Tcl_Event *e = t->cabeca; e; ant = e, e = e->nextPtr) {
        if (e != ev) continue;
        if (ant) ant->nextPtr = e->nextPtr; else t->cabeca = e->nextPtr;
        if (t->cauda == e) t->cauda = ant;
        if (t->marca == e) t->marca = ant;
        return;
    }
}

int Tcl_ServiceEvent(int fl) {
    if (Tcl_AsyncReady()) { (void)Tcl_AsyncInvoke(0, 0); return 1; }
    if (!(fl & TCL_ALL_EVENTS)) fl = TCL_ALL_EVENTS;
    EstThr *t = est();
    pthread_mutex_lock(&t->mfila);
    for (Tcl_Event *e = t->cabeca; e; e = e->nextPtr) {
        Tcl_EventProc *p = e->proc;
        if (!p) continue;                             /* em atendimento num nível de cima */
        e->proc = 0;
        pthread_mutex_unlock(&t->mfila);
        int r = p(e, fl);
        pthread_mutex_lock(&t->mfila);
        if (r) {
            tira(t, e);
            pthread_mutex_unlock(&t->mfila);
            Tcl_Free((char *)e);
            return 1;
        }
        e->proc = p;
    }
    pthread_mutex_unlock(&t->mfila);
    return 0;
}

void Tcl_DeleteEvents(Tcl_EventDeleteProc *proc, ClientData cd) {
    if (!proc) return;
    EstThr *t = est();
    pthread_mutex_lock(&t->mfila);
    for (Tcl_Event *e = t->cabeca, *n; e; e = n) {
        n = e->nextPtr;
        if (proc(e, cd)) { tira(t, e); Tcl_Free((char *)e); }
    }
    pthread_mutex_unlock(&t->mfila);
}

void Tcl_CreateEventSource(Tcl_EventSetupProc *s, Tcl_EventCheckProc *c, ClientData cd) {
    EstThr *t = est();
    Fonte *f = calloc(1, sizeof *f);
    if (!f) return;
    f->setup = s; f->check = c; f->cd = cd;
    Fonte **pp = &t->fontes;                          /* no fim: as fontes rodam na ordem em que entraram */
    while (*pp) pp = &(*pp)->prox;
    *pp = f;
}
void Tcl_DeleteEventSource(Tcl_EventSetupProc *s, Tcl_EventCheckProc *c, ClientData cd) {
    EstThr *t = est();
    for (Fonte **pp = &t->fontes; *pp; pp = &(*pp)->prox)
        if ((*pp)->setup == s && (*pp)->check == c && (*pp)->cd == cd) { Fonte *f = *pp; *pp = f->prox; free(f); return; }
}

void Tcl_SetMaxBlockTime(Tcl_Time *tp) {
    if (!tp) return;
    EstThr *t = est();
    if (!t->bloqueioDef || tp->sec < t->bloqueio.sec || (tp->sec == t->bloqueio.sec && tp->usec < t->bloqueio.usec)) {
        t->bloqueio = *tp; t->bloqueioDef = 1;
    }
    if (!t->servindo) Tcl_SetTimer(&t->bloqueio);
}

int Tcl_SetServiceMode(int modo) {
    EstThr *t = est();
    int v = t->modo;
    t->modo = modo;
    Tcl_ServiceModeHook(modo);
    return v;
}
int Tcl_GetServiceMode(void) { return est()->modo; }

/* ---------------------------------------------------------------- temporizadores (uma fonte de eventos) */
static int ev_temp(Tcl_Event *ev, int fl) {
    (void)ev;
    if (!(fl & TCL_TIMER_EVENTS)) return 0;
    EstThr *t = est();
    t->tempEnfileirado = 0;
    int ger = ++t->gerTemp;
    for (;;) {
        Tcl_Time agora;
        mos_tcl12e_agora(&agora);
        Temp *x = t->temps;
        if (!x || !antes(&x->quando, &agora) || x->geracao >= ger) break;   /* os criados agora esperam */
        t->temps = x->prox;
        Tcl_TimerProc *p = x->proc;
        ClientData cd = x->cd;
        free(x);
        p(cd);
    }
    return 1;
}
static void temp_setup(ClientData cd, int fl) {
    (void)cd;
    if (!(fl & TCL_TIMER_EVENTS)) return;
    EstThr *t = est();
    if (!t->temps) return;
    Tcl_Time agora, d;
    mos_tcl12e_agora(&agora);
    long ms = ms_ate(&agora, &t->temps->quando);
    if (ms < 0) ms = 0;
    d.sec = ms / 1000; d.usec = (ms % 1000) * 1000;
    if (!ms) { long us = (t->temps->quando.sec - agora.sec) * 1000000 + (t->temps->quando.usec - agora.usec); d.usec = us > 0 ? us : 0; }
    Tcl_SetMaxBlockTime(&d);
}
static void temp_check(ClientData cd, int fl) {
    (void)cd;
    if (!(fl & TCL_TIMER_EVENTS)) return;
    EstThr *t = est();
    if (!t->temps || t->tempEnfileirado) return;
    Tcl_Time agora;
    mos_tcl12e_agora(&agora);
    if (!antes(&t->temps->quando, &agora)) return;
    Tcl_Event *e = (Tcl_Event *)Tcl_Alloc(sizeof *e);
    e->proc = ev_temp;
    Tcl_QueueEvent(e, TCL_QUEUE_TAIL);
    t->tempEnfileirado = 1;
}
static void fonte_temp(EstThr *t) {
    for (Fonte *f = t->fontes; f; f = f->prox) if (f->setup == temp_setup) return;
    Tcl_CreateEventSource(temp_setup, temp_check, 0);
}

Tcl_TimerToken Tcl_CreateTimerHandler(int ms, Tcl_TimerProc *proc, ClientData cd) {
    EstThr *t = est();
    fonte_temp(t);
    Temp *x = calloc(1, sizeof *x);
    if (!x) return 0;
    mos_tcl12e_agora(&x->quando);
    if (ms < 0) ms = 0;
    x->quando.usec += (ms % 1000) * 1000;
    x->quando.sec += ms / 1000 + x->quando.usec / 1000000;
    x->quando.usec %= 1000000;
    x->proc = proc; x->cd = cd;
    x->geracao = t->gerTemp + 1;
    pthread_mutex_lock(&g_mthr);
    x->id = g_prox_temp++;
    pthread_mutex_unlock(&g_mthr);
    Temp **pp = &t->temps;
    while (*pp && antes(&(*pp)->quando, &x->quando)) pp = &(*pp)->prox;
    x->prox = *pp;
    *pp = x;
    return (Tcl_TimerToken)(intptr_t)x->id;
}
void Tcl_DeleteTimerHandler(Tcl_TimerToken tok) {
    if (!tok) return;
    EstThr *t = est();
    for (Temp **pp = &t->temps; *pp; pp = &(*pp)->prox)
        if ((*pp)->id == (long)(intptr_t)tok) { Temp *x = *pp; *pp = x->prox; free(x); return; }
}

/* ---------------------------------------------------------------- tarefas ociosas */
void Tcl_DoWhenIdle(Tcl_IdleProc *proc, ClientData cd) {
    EstThr *t = est();
    Ocioso *x = calloc(1, sizeof *x);
    if (!x) return;
    x->proc = proc; x->cd = cd; x->geracao = t->gerOcioso;
    Ocioso **pp = &t->ociosos;
    while (*pp) pp = &(*pp)->prox;
    *pp = x;
    Tcl_Time zero = {0, 0};
    Tcl_SetMaxBlockTime(&zero);
}
void Tcl_CancelIdleCall(Tcl_IdleProc *proc, ClientData cd) {
    EstThr *t = est();
    for (Ocioso **pp = &t->ociosos; *pp;) {
        if ((*pp)->proc == proc && (*pp)->cd == cd) { Ocioso *x = *pp; *pp = x->prox; free(x); }
        else pp = &(*pp)->prox;
    }
}
static int roda_ociosos(EstThr *t) {
    if (!t->ociosos) return 0;
    int ger = t->gerOcioso++;
    while (t->ociosos && t->ociosos->geracao <= ger) {
        Ocioso *x = t->ociosos;
        t->ociosos = x->prox;
        Tcl_IdleProc *p = x->proc;
        ClientData cd = x->cd;
        free(x);
        p(cd);
    }
    if (t->ociosos) { Tcl_Time zero = {0, 0}; Tcl_SetMaxBlockTime(&zero); }
    return 1;
}
int mos_tcl12e_ha_ociosos(void) { return est()->ociosos != 0; }

/* ---------------------------------------------------------------- laço */
int Tcl_DoOneEvent(int fl) {
    EstThr *t = est();
    if (!(fl & TCL_ALL_EVENTS)) fl |= TCL_ALL_EVENTS;
    int velho = t->modo;
    t->modo = TCL_SERVICE_NONE;
    int r = 0;
    if ((fl & TCL_ALL_EVENTS) == TCL_IDLE_EVENTS) {    /* só ociosos */
        r = roda_ociosos(t);
        t->modo = velho;
        return r;
    }
    for (;;) {
        if (Tcl_ServiceEvent(fl)) { r = 1; break; }
        if (fl & TCL_DONT_WAIT) { t->bloqueio.sec = t->bloqueio.usec = 0; t->bloqueioDef = 1; }
        else t->bloqueioDef = 0;
        t->servindo = 1;
        for (Fonte *f = t->fontes; f; f = f->prox) if (f->setup) f->setup(f->cd, fl);
        t->servindo = 0;
        if ((fl & TCL_IDLE_EVENTS) && t->ociosos) { t->bloqueio.sec = t->bloqueio.usec = 0; t->bloqueioDef = 1; }
        t->timerDef = 0;                              /* o prazo vem só do SetMaxBlockTime desta volta */
        int w = Tcl_WaitForEvent(t->bloqueioDef ? &t->bloqueio : 0);
        for (Fonte *f = t->fontes; f; f = f->prox) if (f->check) f->check(f->cd, fl);
        if (Tcl_ServiceEvent(fl)) { r = 1; break; }
        if ((fl & TCL_IDLE_EVENTS) && roda_ociosos(t)) { r = 1; break; }
        if (fl & TCL_DONT_WAIT) break;
        if (w < 0) break;                             /* nada que possa acordar: esperaria para sempre */
    }
    t->modo = velho;
    return r;
}

int Tcl_ServiceAll(void) {
    EstThr *t = est();
    if (t->modo == TCL_SERVICE_NONE) return 0;
    int r = 0;
    t->modo = TCL_SERVICE_NONE;
    if (Tcl_AsyncReady()) { (void)Tcl_AsyncInvoke(0, 0); r = 1; }
    t->bloqueioDef = 0;
    t->servindo = 1;
    for (Fonte *f = t->fontes; f; f = f->prox) if (f->setup) f->setup(f->cd, TCL_ALL_EVENTS);
    for (Fonte *f = t->fontes; f; f = f->prox) if (f->check) f->check(f->cd, TCL_ALL_EVENTS);
    t->servindo = 0;
    while (Tcl_ServiceEvent(0)) r = 1;
    if (roda_ociosos(t)) r = 1;
    if (!t->bloqueioDef) Tcl_SetTimer(0); else Tcl_SetTimer(&t->bloqueio);
    t->modo = TCL_SERVICE_ALL;
    return r;
}
