/*
 * mOS — a64rt: perfil por amostragem dos processos arm64 (diagnóstico, desligado por padrão).
 *
 * Liga com MOS_A64_PERFIL=<ms> no ambiente do processo (mosctl.py abrir --env MOS_A64_PERFIL=20 ...); os filhos que
 * herdam o ambiente também amostram. MOS_A64_PERFIL_DUMP=<s> muda o intervalo dos relatórios (padrão 120 s); há um
 * relatório também no exit() do guest. Tudo sai no stderr do runtime (o serial, com /Sistema/Biblioteca/stderr-serial),
 * em linhas que começam com "a64rt-perfil pid N".
 *
 * Uma thread só do host (rt_host_thread) acorda a cada período e, para cada thread do guest:
 *  - fora do motor (!in_guest) ou numa syscall (in_svc): conta a categoria, sem parar a thread (a syscall da principal
 *    entra num histograma pelo número);
 *  - no motor: suspende (MOS_THR_SUSPEND), espera sair da CPU, lê o rip do host (MOS_THR_GETSTATE) e retoma.
 *    rip num bloco traduzido = pc guest exato do último ponto de falha (a64_jit_where); nos stubs = despacho;
 *    no texto do runtime = interpretador, helper, despachante ou tradução (J.lock desta thread). Fora do bloco, o pc
 *    guest vem do primeiro endereço de retorno da pilha do host que cai num bloco (helper chamado pelo código gerado),
 *    ou de c->pc.
 * Histogramas (sem as amostras de tradução, que não são tempo do código guest): pc guest da thread principal, pc guest das outras, rip do runtime da principal (deslocamento no
 * a64rt.mos, para o nm) e syscalls da principal. Nada disso roda com o perfil desligado: o custo é um teste de
 * rt_perfil_ms no JIT_WP e na publicação do W^X, e um de prof_on nos helpers do interpretador (jit_core.c).
 */
#include "rt.h"

int rt_perfil_ms, rt_perfil_dump_s = 120;
volatile u64 rt_perfil_wp, rt_perfil_pub_all, rt_perfil_pub_pages;

enum { C_JIT, C_STUB, C_TRAD, C_RT, C_SVC, C_FORA, C_NPAROU, C_OUTRO, C_N };
static const char *const cat_nome[C_N] = {"jit", "despacho", "traducao", "runtime", "syscall", "fora", "nao_parou", "outro"};

typedef struct { u64 k; u64 n; } ent;          /* k = chave + 1 (0 = livre) */
typedef struct {
    ent *t;
    u32 cap;                                   /* potência de 2 */
    u64 perdidas;                              /* tabela cheia */
} hist;

#define PF_THR 256
typedef struct { long tid; u64 c[C_N], ult[C_N]; } thr_st;

static struct {
    hist hm, ho, hr, hs;                       /* principal, outras, rip do runtime (principal), syscalls (principal) */
    hist hc;                                   /* principal parada no rt_sys: quem chamou (1º e 2º endereço de retorno do runtime) */
    thr_st *st;
    u64 amostras, t0, prox;
    long pid;
    volatile int trava;
} P;

static int hist_new(hist *h, u32 cap) {
    h->t = rt_alloc((u64)cap * sizeof(ent));
    h->cap = cap;
    h->perdidas = 0;
    if (h->t) memset(h->t, 0, (u64)cap * sizeof(ent));
    return h->t != 0;
}

static void hist_add(hist *h, u64 k) {
    if (!h->t) return;
    k += 1;
    u32 m = h->cap - 1, i = (u32)((k * 0x9E3779B97F4A7C15ULL) >> 40) & m;
    for (u32 j = 0; j < 64; j++, i = (i + 1) & m) {
        if (h->t[i].k == k) { h->t[i].n++; return; }
        if (!h->t[i].k) { h->t[i].k = k; h->t[i].n = 1; return; }
    }
    h->perdidas++;
}

/* as max maiores entradas, em ordem; idx[] recebe os índices na tabela */
static int hist_top(const hist *h, u32 *idx, int max) {
    int n = 0;
    if (!h->t) return 0;
    for (u32 i = 0; i < h->cap; i++) {
        u64 v = h->t[i].n;
        if (!v) continue;
        if (n == max && v <= h->t[idx[n - 1]].n) continue;
        int p = n < max ? n++ : max - 1;
        while (p > 0 && h->t[idx[p - 1]].n < v) { idx[p] = idx[p - 1]; p--; }
        idx[p] = i;
    }
    return n;
}

static u64 hist_total(const hist *h) {
    u64 s = 0;
    if (h->t) for (u32 i = 0; i < h->cap; i++) s += h->t[i].n;
    return s;
}

/* pc guest de uma thread parada fora do bloco: o primeiro endereço de retorno na pilha do host que cai num bloco
 * (helper do interpretador chamado pelo código gerado), senão c->pc */
static u64 guest_pc_fora(rt_thread_t *T, u64 rsp) {
    u64 top = (u64)T + A64RT_HSTACK;
    a64_u64 gpc;
    if (rsp >= (u64)T && rsp < top && !(rsp & 7)) {
        int n = 0;
        for (u64 a = rsp; a + 8 <= top && n < 1024; a += 8, n++) {
            u64 v = *(volatile u64 *)a;
            if (a64_jit_where(&T->cpu, v, &gpc) == A64_JW_BLOCO) return gpc;
        }
    }
    return T->cpu.pc;
}

/* syscall do próprio runtime (trava ocupada, proteção de página, consulta de arquivo...): os dois primeiros endereços
 * de retorno do texto do runtime na pilha do host, a partir do rsp (o rt_sys é folha: [rsp] é quem chamou). A chave
 * junta os dois deslocamentos (32 bits cada). */
static void chamadores(rt_thread_t *T, u64 rsp) {
    u64 top = (u64)T + A64RT_HSTACK, r[2] = {0, 0};
    int n = 0;
    if (rsp < (u64)T || rsp >= top || (rsp & 7)) return;
    for (u64 a = rsp; a + 8 <= top && a < rsp + 4096 && n < 2; a += 8) {
        u64 v = *(volatile u64 *)a;
        if (v > rt_text_lo && v < rt_text_hi) r[n++] = v - rt_text_lo;
    }
    hist_add(&P.hc, (r[0] & 0xffffffffULL) | r[1] << 32);
}

static void amostra(rt_thread_t *T, int slot, int principal) {
    thr_st *s = &P.st[slot < PF_THR ? slot : PF_THR - 1];
    s->tid = T->tid;
    if (!T->in_guest) { s->c[C_FORA]++; return; }
    if (T->in_svc) {
        s->c[C_SVC]++;
        if (principal) hist_add(&P.hs, (u64)(T->syscall_nr + 0x10000));
        return;
    }
    long tid = T->tid;
    if (RS3(SYS_THREADCTL, MOS_THR_SUSPEND, tid, 0) < 0) { s->c[C_NPAROU]++; return; }
    int parou = 0;
    for (int k = 0; k < 200 && !parou; k++) {
        if (RS3(SYS_THREADCTL, MOS_THR_STOPPED, tid, 0) == 1) parou = 1;
        else RS0(SYS_YIELD);
    }
    u64 regs[21];
    if (!parou || RS3(SYS_THREADCTL, MOS_THR_GETSTATE, tid, regs) != 0) {
        s->c[C_NPAROU]++;
    } else if (T->in_svc || !T->in_guest) {
        s->c[T->in_svc ? C_SVC : C_FORA]++;
        if (T->in_svc && principal) hist_add(&P.hs, (u64)(T->syscall_nr + 0x10000));
    } else {
        u64 rip = regs[16], rsp = regs[7];
        a64_u64 gpc = 0;
        hist *hg = principal ? &P.hm : &P.ho;
        int w = a64_jit_where(&T->cpu, rip, &gpc);
        if (w == A64_JW_BLOCO) { s->c[C_JIT]++; hist_add(hg, gpc); }
        else if (w == A64_JW_STUB) { s->c[C_STUB]++; hist_add(hg, T->cpu.pc); }
        else if (rip >= rt_text_lo && rip < rt_text_hi) {
            s->c[w == A64_JW_TRADUZ ? C_TRAD : C_RT]++;
            if (w != A64_JW_TRADUZ) hist_add(hg, guest_pc_fora(T, rsp));   /* a tradução não é tempo do código guest */
            if (principal) {
                hist_add(&P.hr, rip - rt_text_lo);
                if (rip >= (u64)rt_sys && rip < (u64)rt_sys + 32) chamadores(T, rsp);
            }
        } else s->c[C_OUTRO]++;
    }
    RS3(SYS_THREADCTL, MOS_THR_RESUME, tid, 0);
}

/* imagem de cada pc (o SYS_DYLD FIND por entrada; cache por 64 KiB) */
#define IMG_N 96
typedef struct { long id; u64 n; } img_ac;
static void dump_imagens(const char *pre, const hist *h) {
    static img_ac ac[IMG_N];
    static struct { u64 pg; long id; } cache[1024];
    int na = 0;
    u64 sem = 0;
    memset(cache, 0xff, sizeof cache);
    for (u32 i = 0; i < h->cap; i++) {
        if (!h->t || !h->t[i].n) continue;
        u64 pc = h->t[i].k - 1, pg = pc >> 16;
        u32 ci = (u32)(pg & 1023);
        long id;
        if (cache[ci].pg == pg) id = cache[ci].id;
        else { id = rt_guest_image(pc, 0, 0); cache[ci].pg = pg; cache[ci].id = id; }
        int j;
        for (j = 0; j < na && ac[j].id != id; j++) {}
        if (j == na) { if (na == IMG_N) { sem += h->t[i].n; continue; } ac[na].id = id; ac[na].n = 0; na++; }
        ac[j].n += h->t[i].n;
    }
    for (int k = 0; k < 16 && k < na; k++) {
        int b = k;
        for (int j = k + 1; j < na; j++) if (ac[j].n > ac[b].n) b = j;
        img_ac x = ac[k]; ac[k] = ac[b]; ac[b] = x;
        char nome[160];
        u64 amostra_pc = 0;
        /* o nome: qualquer pc da imagem serve; procura um */
        for (u32 i = 0; i < h->cap && !amostra_pc; i++)
            if (h->t[i].n) {
                u64 pc = h->t[i].k - 1;
                u32 ci = (u32)((pc >> 16) & 1023);
                if (cache[ci].pg == pc >> 16 && cache[ci].id == ac[k].id) amostra_pc = pc;
            }
        if (ac[k].id == -1) rt_fmt(nome, sizeof nome, "anônima");
        else if (amostra_pc) rt_guest_image(amostra_pc, nome, sizeof nome);
        else rt_fmt(nome, sizeof nome, "id %ld", ac[k].id);
        rt_log("%s img %s %lu\n", pre, nome, ac[k].n);
    }
    if (sem) rt_log("%s img (outras) %lu\n", pre, sem);
}

static void dump_pcs(const char *pre, const char *rot, const hist *h, int max) {
    static u32 idx[128];
    char site[160];
    int n = hist_top(h, idx, max > 128 ? 128 : max);
    for (int i = 0; i < n; i++) {
        rt_guest_site(h->t[idx[i]].k - 1, site, sizeof site);
        rt_log("%s %s %s %lu\n", pre, rot, site, h->t[idx[i]].n);
    }
}

void rt_perfil_dump(const char *quando) {
    if (!rt_perfil_ms || !P.st) return;
    while (__atomic_exchange_n(&P.trava, 1, __ATOMIC_ACQUIRE)) RS0(SYS_YIELD);
    char pre[48];
    rt_fmt(pre, sizeof pre, "a64rt-perfil pid %ld", P.pid);
    u64 agora = (u64)RS0(SYS_TIME);
    rt_log("%s %s t=%lu s amostras=%lu periodo=%d ms perdidas=%lu/%lu/%lu\n", pre, quando, (agora - P.t0) / 1000,
           P.amostras, rt_perfil_ms, P.hm.perdidas, P.ho.perdidas, P.hr.perdidas);
#ifdef A64_HAVE_JIT
    a64_jit_counters j;
    a64_jit_counters_get(&j);
    rt_log("%s jit blocos=%lu esvaziamentos=%lu codigo=%lu KiB falhas_escrita=%lu invalidados=%lu volateis=%lu stale=%lu\n",
           pre, j.ntrans, j.nflush, j.code_bytes >> 10, j.nwfault, j.ninval, j.nvol, j.nstale);
    rt_log("%s jit inval_chamadas=%lu inval_paginas=%lu inval_largas=%lu h_interp=%lu h_exec=%lu interp_run=%lu link=%lu ind=%lu icache=%lu sem_trava=%lu elo_adiado=%lu\n",
           pre, j.ninvcall, j.ninvpages, j.ninvbig, j.nh_interp, j.nh_exec, j.ninterp_run, j.nlink, j.nind, j.nicache,
           j.nfast, j.nlinkskip);
#endif
    rt_log("%s wx trocas=%lu publica_tudo=%lu publica_paginas=%lu\n", pre, rt_perfil_wp, rt_perfil_pub_all, rt_perfil_pub_pages);
    /* threads: a principal (entrada 0) e as que mais amostras tiveram fora de syscall */
    static u8 usado[PF_THR];
    memset(usado, 0, sizeof usado);
    for (int k = 0; k < 10; k++) {
        int b = -1;
        u64 bv = 0;
        if (k == 0) { if (P.st[0].tid) b = 0; else continue; }
        else for (int i = 0; i < PF_THR; i++) {
            if (usado[i] || !P.st[i].tid) continue;
            u64 v = 0;
            for (int c = 0; c < C_N; c++) if (c != C_SVC && c != C_FORA) v += P.st[i].c[c];
            if (b < 0 || v > bv) { b = i; bv = v; }
        }
        if (b < 0) break;
        usado[b] = 1;
        thr_st *s = &P.st[b];
        char lin[400];
        unsigned o = rt_fmt(lin, sizeof lin, "%s thr tid=%ld%s", pre, s->tid, b == 0 ? " principal" : "");
        for (int c = 0; c < C_N; c++) o += rt_fmt(lin + o, sizeof lin - o, " %s=%lu(+%lu)", cat_nome[c], s->c[c], s->c[c] - s->ult[c]);
        rt_log("%s\n", lin);
    }
    for (int i = 0; i < PF_THR; i++) for (int c = 0; c < C_N; c++) P.st[i].ult[c] = P.st[i].c[c];
    char pm[64];
    rt_fmt(pm, sizeof pm, "%s principal", pre);
    rt_log("%s total %lu\n", pm, hist_total(&P.hm));
    dump_imagens(pm, &P.hm);
    dump_pcs(pm, "pc", &P.hm, 80);
    {
        static u32 idx[32];
        int n = hist_top(&P.hr, idx, 30);
        for (int i = 0; i < n; i++) rt_log("%s rt +0x%lx %lu\n", pm, P.hr.t[idx[i]].k - 1, P.hr.t[idx[i]].n);
        n = hist_top(&P.hc, idx, 20);
        for (int i = 0; i < n; i++) {
            u64 k = P.hc.t[idx[i]].k - 1;
            rt_log("%s rt_sys +0x%lx <- +0x%lx %lu\n", pm, k & 0xffffffffULL, k >> 32, P.hc.t[idx[i]].n);
        }
        n = hist_top(&P.hs, idx, 12);
        for (int i = 0; i < n; i++) rt_log("%s sys %ld %lu\n", pm, (long)(P.hs.t[idx[i]].k - 1) - 0x10000, P.hs.t[idx[i]].n);
    }
    char po[64];
    rt_fmt(po, sizeof po, "%s outras", pre);
    rt_log("%s total %lu\n", po, hist_total(&P.ho));
    dump_imagens(po, &P.ho);
    dump_pcs(po, "pc", &P.ho, 25);
    rt_log("%s fim\n", pre);
    __atomic_store_n(&P.trava, 0, __ATOMIC_RELEASE);
}

static void perfil_laco(rt_thread_t *self) {
    for (;;) {
        RS1(SYS_SLEEP, rt_perfil_ms);
        if (!rt_perfil_ms) continue;
        while (__atomic_exchange_n(&P.trava, 1, __ATOMIC_ACQUIRE)) RS0(SYS_YIELD);
        rt_thread_t *M = rt_thread_slot(0);
        for (int i = 0; i < RT_MAX_THREADS; i++) {
            rt_thread_t *T = rt_thread_slot(i);
            if (!T) break;
            if (T == self || T->host_fn || __atomic_load_n(&T->state, __ATOMIC_ACQUIRE) != 1 || T->tid <= 0) continue;
            amostra(T, i, T == M);
        }
        P.amostras++;
        __atomic_store_n(&P.trava, 0, __ATOMIC_RELEASE);
        u64 agora = (u64)RS0(SYS_TIME);
        if (agora >= P.prox) {
            P.prox = agora + (u64)rt_perfil_dump_s * 1000;
            rt_perfil_dump("periódico");
        }
    }
}

void rt_perfil_start(void) {
    P.pid = RS0(SYS_GETPID);
    P.st = rt_alloc(sizeof(thr_st) * PF_THR);
    if (!P.st || !hist_new(&P.hm, 1u << 17) || !hist_new(&P.ho, 1u << 13) || !hist_new(&P.hr, 1u << 13) ||
        !hist_new(&P.hs, 1u << 9) || !hist_new(&P.hc, 1u << 10)) {
        rt_log("a64rt-perfil pid %ld: sem memória para as tabelas; perfil desligado\n", P.pid);
        rt_perfil_ms = 0;
        return;
    }
    memset(P.st, 0, sizeof(thr_st) * PF_THR);
    P.t0 = (u64)RS0(SYS_TIME);
    P.prox = P.t0 + (u64)rt_perfil_dump_s * 1000;
#ifdef A64_HAVE_JIT
    a64_jit_prof(1);
#endif
    long tid = rt_host_thread(perfil_laco);
    if (tid < 0) {
        rt_log("a64rt-perfil pid %ld: thread do amostrador não nasceu (%ld); perfil desligado\n", P.pid, tid);
        rt_perfil_ms = 0;
        return;
    }
    rt_log("a64rt-perfil pid %ld: amostrando a cada %d ms (relatório a cada %d s), amostrador tid %ld\n",
           P.pid, rt_perfil_ms, rt_perfil_dump_s, tid);
}
