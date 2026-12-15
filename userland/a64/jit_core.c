/*
 * mOS — tradutor arm64 (frente JIT): núcleo do tradutor dinâmico.
 *   - regiões de código (RWX) e de metadados, stubs comuns, tabela de helpers
 *   - despachante (a64_jit_run): cache de saltos por thread → hash global → tradução
 *   - encadeamento direto de blocos (remendo atômico do rel32), desencadeamento na invalidação
 *   - invalidação por intervalo, proteção de escrita das páginas traduzidas (rede de segurança)
 *     com páginas "voláteis" passando a blocos que conferem o próprio código
 *   - esvaziamento total com quiescência das threads quando o cache enche
 *   - recuperação exata do estado do guest numa falha dentro do código gerado
 * Multithread: cache COMPARTILHADO; uma trava global para tradução/encadeamento/invalidação,
 * leituras do cache por thread sem trava. Código nunca é liberado enquanto alguma thread pode
 * estar dentro dele (só no esvaziamento total, com todas as threads fora).
 */
#include "jit.h"
#include "a64_mem.h"
#include "jit_share.h"
#include "jit_teto.h"

#ifdef _WIN32
#include <windows.h>
#endif

jit_globals jit_g;
static volatile int fbs_on;          /* estatística do interpretador ligada (a64_jit_fbstat) */
static volatile int prof_on;         /* contadores do perfil ligados (a64_jit_prof) */

/* ---------------------------------------------------------------------------------------------
 * Host: memória executável e proteção de páginas
 * ------------------------------------------------------------------------------------------- */
#ifdef _WIN32
static void *host_alloc(a64_u64 n) { return VirtualAlloc(NULL, (SIZE_T)n, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE); }
/* protect: 1 = tirar escrita se gravável (1 se fez); 0 = devolver escrita; 2 = consultar se gravável */
static int host_wprotect(a64_u64 page, int protect) {
    MEMORY_BASIC_INFORMATION mbi;
    if (!VirtualQuery((void *)(uintptr_t)page, &mbi, sizeof mbi) || mbi.State != MEM_COMMIT) return 0;
    DWORD p = mbi.Protect & 0xFF, np, old;
    if (protect == 2) return p == PAGE_READWRITE || p == PAGE_EXECUTE_READWRITE || p == PAGE_WRITECOPY || p == PAGE_EXECUTE_WRITECOPY;
    if (protect) {
        if (p == PAGE_READWRITE) np = PAGE_READONLY;
        else if (p == PAGE_EXECUTE_READWRITE) np = PAGE_EXECUTE_READ;
        else return 0;
    } else {
        if (p == PAGE_READONLY) np = PAGE_READWRITE;
        else if (p == PAGE_EXECUTE_READ) np = PAGE_EXECUTE_READWRITE;
        else return 1;
    }
    return VirtualProtect((void *)(uintptr_t)page, (SIZE_T)JIT_PAGE, np, &old) ? 1 : 0;
}
#else
static void *host_alloc(a64_u64 n) { return a64_host_jit_alloc(n); }
static int host_wprotect(a64_u64 page, int protect) { return a64_host_jit_wprotect(page, protect); }
#endif

/* ---------------------------------------------------------------------------------------------
 * Travas (spin; seções curtas)
 * ------------------------------------------------------------------------------------------- */
typedef volatile int jlock;
static inline void lk(jlock *l) {
    a64_u32 n = 0;
    while (__atomic_exchange_n(l, 1, __ATOMIC_ACQUIRE)) while (*l) a64_host_spin(n++);
}
static inline void ulk(jlock *l) { __atomic_store_n(l, 0, __ATOMIC_RELEASE); }
static inline int trylk(jlock *l) { return !*l && !__atomic_exchange_n(l, 1, __ATOMIC_ACQUIRE); }

/* ---------------------------------------------------------------------------------------------
 * Estado global
 * ------------------------------------------------------------------------------------------- */
/* tamanhos: cache cheio = esvaziamento total e recomeço. No mOS a memória do runtime é sob demanda (rt_alloc, SYS_MMAP
 * modo 3): só as páginas tocadas viram RAM, então a reserva grande custa o que o processo de fato traduz. Com 8 MiB
 * (até 14 dez. 2026) o VS Code arm64 esvaziava o cache a cada ~10 s e a thread principal passava 2/3 do tempo
 * traduzindo (perfil por amostragem, docs/tradutor-arm64.md). O tamanho sai no jit_init (jit_teto.h): até
 * A64_JIT_CODE_MIB, no máximo 1/4 da RAM livre nessa hora (a64_host_mem_livre), no mínimo 8 MiB. Dados = metade,
 * blocos = código/128 B, hash proporcional. */
#ifndef A64_JIT_CODE_MIB
#define A64_JIT_CODE_MIB 256
#endif
#define CODE_SIZE   J.code_size
#define DATA_SIZE   (CODE_SIZE / 2)
#define MAX_BLKS    J.max_blks
#define HASH_BITS   J.hash_bits
#define PGH_BITS    14
#define VOLATILE_AFTER 2            /* invalidações por escrita até a página virar volátil */

typedef struct jpage {
    a64_u64 page;
    jblk *blocks;
    struct jpage *next;
    int wp, wp_ever, ninval, vol, pending;
    int ro_state;                   /* 0 desconhecido, 1 arquivo RO, 2 não */
    a64_u64 file_id, file_off;
} jpage;

static struct {
    volatile int inited;
    a64_u64 code_size;              /* fixos depois do jit_init (jit_teto.h) */
    a64_u32 max_blks, hash_bits;
    jlock lock;                     /* tradução, hash, encadeamento, invalidação, esvaziamento */
    jlock wplock;                   /* páginas (proteção) — tomada também pelo handler de falhas */
    a64_u8 *code_base, *code_start, *code_ptr, *code_end;
    a64_u8 *data_base, *data_ptr, *data_end;
    jblk **hash;
    jpage **pgh;
    jblk **order; volatile a64_u32 nblk;
    jthr *volatile threads;
    volatile int flush_active, pending;
    int (*enter)(a64_cpu *, void *);
    a64_u64 nflush, ntrans, nwfault, nstale, ninval, nvol;
    a64_u64 ninvcall, ninvpages, ninvbig, nh_interp, nh_exec, ninterp_run;   /* perfil (a64_jit_prof) */
    a64_u64 nfast, nlinkskip;       /* falta do jc resolvida sem J.lock; elo adiado porque a trava estava ocupada */
    a64_u64 nret[128];               /* saídas do código gerado por motivo (estatística) */
} J;

void *jit_data_alloc(a64_u64 n) {
    n = (n + 15) & ~15ull;
    if (J.data_ptr + n > J.data_end) return NULL;
    void *r = J.data_ptr;
    J.data_ptr += n;
    return r;
}
void jit_code_space(a64_u8 **p, a64_u8 **lim) { *p = J.code_ptr; *lim = J.code_end; }
void jit_code_commit(a64_u8 *end) { J.code_ptr = (a64_u8 *)(((uintptr_t)end + 15) & ~(uintptr_t)15); }

static inline a64_u32 hpc(a64_u64 pc) { return (a64_u32)((pc >> 2) ^ (pc >> (2 + HASH_BITS))) & ((1u << HASH_BITS) - 1); }
static inline a64_u32 hpg(a64_u64 pg) { return (a64_u32)((pg >> 12) ^ (pg >> (12 + PGH_BITS))) & ((1u << PGH_BITS) - 1); }
static inline a64_u32 hjc(a64_u64 pc) { return (a64_u32)(pc >> 2) & ((1u << JIT_JC_BITS) - 1); }

static jblk *hash_find(a64_u64 pc) {
    for (jblk *b = J.hash[hpc(pc)]; b; b = b->hnext) if (b->pc == pc && !b->dead) return b;
    return NULL;
}
/* A tabela também é lida sem J.lock (hash_find_lf), por quem está com in_jit = 1: o esvaziamento espera essas
 * threads antes de zerar a tabela e reusar a arena, e kill_block não solta memória (o bloco morto continua lá até o
 * esvaziamento). Inserção pela cabeça com o bloco já preenchido (release); remoção religa o anterior, e quem estava
 * em cima do removido segue pelo hnext dele, que não muda. */
static void hash_insert(jblk *b) {
    jblk **h = &J.hash[hpc(b->pc)];
    b->hnext = *h;
    __atomic_store_n(h, b, __ATOMIC_RELEASE);
}
static jblk *hash_find_lf(a64_u64 pc) {
    for (jblk *b = __atomic_load_n(&J.hash[hpc(pc)], __ATOMIC_ACQUIRE); b; b = __atomic_load_n(&b->hnext, __ATOMIC_ACQUIRE))
        if (b->pc == pc && !__atomic_load_n(&b->dead, __ATOMIC_ACQUIRE)) return b;
    return NULL;
}
static void hash_remove(jblk *b) {
    jblk **pp = &J.hash[hpc(b->pc)];
    while (*pp && *pp != b) pp = &(*pp)->hnext;
    if (*pp) __atomic_store_n(pp, b->hnext, __ATOMIC_RELEASE);
}
static jpage *page_find(a64_u64 pg) {
    for (jpage *p = J.pgh[hpg(pg)]; p; p = p->next) if (p->page == pg) return p;
    return NULL;
}
/* páginas voláteis (código e dados misturados, escritas sem parar): lembradas fora do arena,
 * para sobreviver ao esvaziamento total. Conjunto aberto; cheio = esquece (só custa falhas). */
#define VOLSET_N 4096
static a64_u64 volset[VOLSET_N];
static int volset_has(a64_u64 pg) {
    a64_u32 h = (a64_u32)(pg >> 12) & (VOLSET_N - 1);
    for (int k = 0; k < 16; k++) {
        a64_u64 v = volset[(h + k) & (VOLSET_N - 1)];
        if (v == pg + 1) return 1;
        if (!v) return 0;
    }
    return 0;
}
static void volset_add(a64_u64 pg) {
    a64_u32 h = (a64_u32)(pg >> 12) & (VOLSET_N - 1);
    for (int k = 0; k < 16; k++) {
        a64_u64 *v = &volset[(h + k) & (VOLSET_N - 1)];
        if (*v == pg + 1) return;
        if (!*v) { *v = pg + 1; return; }
    }
}

static jpage *page_get(a64_u64 pg) {        /* wplock tomada */
    jpage *p = page_find(pg);
    if (p) return p;
    p = jit_data_alloc(sizeof *p);
    if (!p) return NULL;
    __builtin_memset(p, 0, sizeof *p);
    p->page = pg;
    p->vol = volset_has(pg);                /* lembrado entre esvaziamentos */
    p->next = J.pgh[hpg(pg)];
    __atomic_store_n(&J.pgh[hpg(pg)], p, __ATOMIC_RELEASE);   /* lido sem trava em a64_jit_has_code */
    return p;
}

/* bloco que contém um endereço do host (código gerado) */
static jblk *block_by_host(const a64_u8 *a) {
    a64_u32 n = __atomic_load_n(&J.nblk, __ATOMIC_ACQUIRE);
    a64_u32 lo = 0, hi = n;
    while (lo < hi) {
        a64_u32 m = (lo + hi) / 2;
        if (J.order[m]->code <= a) lo = m + 1; else hi = m;
    }
    if (!lo) return NULL;
    jblk *b = J.order[lo - 1];
    return (a >= b->code && a < b->code + b->len) ? b : NULL;
}

/* ---------------------------------------------------------------------------------------------
 * Threads
 * ------------------------------------------------------------------------------------------- */
static void jc_clear(jthr *t) {
    for (unsigned i = 0; i < (1u << JIT_JC_BITS); i++) t->jc[i].pc = ~0ull;
    for (unsigned i = 0; i < JIT_RAS_N; i++) t->ras.e[i].pc = ~0ull;
}

static jthr *thr_get(a64_cpu *c) {
    a64_xmon_bind(c);
    jthr *t = (jthr *)c->jit;
    if (t) return t;
    for (t = J.threads; t; t = t->next)        /* a mesma CPU (quem chamou zerou o a64_cpu) */
        if (t->live && t->cpu == c) break;
    if (!t) for (t = J.threads; t; t = t->next) /* reaproveita uma estrutura de thread encerrada */
        if (!t->live && __atomic_exchange_n(&t->live, 1, __ATOMIC_ACQ_REL) == 0) break;
    if (!t) {
        t = host_alloc(sizeof *t);
        if (!t) return NULL;
        __builtin_memset(t, 0, sizeof *t);
        t->live = 1;
        jthr *h;
        do { h = J.threads; t->next = h; } while (!__atomic_compare_exchange_n(&J.threads, &h, t, 0, __ATOMIC_RELEASE, __ATOMIC_RELAXED));
    }
    lk(&J.lock);                                /* jc_clear não pode correr junto com kill() */
    jc_clear(t);
    t->cpu = c;
    t->in_jit = 0;
    t->saved_rsp = 0;
    ulk(&J.lock);
    c->jit = t;
    c->reserved[13] = (a64_u64)(uintptr_t)&t->jc[0];
    c->reserved[12] = (a64_u64)(uintptr_t)&t->ras;
    return t;
}

void a64_jit_thread_exit(a64_cpu *c) {
    jthr *t = (jthr *)c->jit;
    if (!t) return;
    lk(&J.lock);
    t->cpu = NULL;
    t->in_jit = 0;
    ulk(&J.lock);
    c->jit = NULL;
    __atomic_store_n(&t->live, 0, __ATOMIC_RELEASE);
}

static inline volatile a64_u32 *stop_lo(a64_cpu *c) { return (volatile a64_u32 *)&c->reserved[15]; }
static inline volatile a64_u32 *stop_hi(a64_cpu *c) { return (volatile a64_u32 *)&c->reserved[15] + 1; }

/* Chute para quem já está dentro de um bloco. O código gerado olha este pedido na fronteira:
 * a aresta interna do laço sem memória (emit_backedge), o jmp remendado que volta ao início do
 * traço (emit_exit com alvo <= pc0), o salto indireto e o RET. Todos conferem reserved[15] inteiro
 * (este bit alto) antes de saltar direto. Um elo remendado que não volta ao início é zerado por
 * kill_block e cai no despachante na próxima passagem. Um desvio para a frente já encadeado não
 * confere: essa cadeia pode acabar o bloco corrente (até 64 instruções, sem cruzar página). */
static void kick_all(void) {
    for (jthr *t = J.threads; t; t = t->next) {
        a64_cpu *c = t->cpu;
        if (c) __atomic_store_n(stop_hi(c), 1, __ATOMIC_SEQ_CST);
    }
}

/* ---------------------------------------------------------------------------------------------
 * Invalidação
 * ------------------------------------------------------------------------------------------- */
static void kill_block(jblk *b) {           /* J.lock tomada */
    if (b->dead) return;
    /* seq_cst: a marca fica visível antes da leitura dos jc abaixo; quem achou o bloco sem trava publica no jc,
     * passa por uma barreira e relê dead (jit_loop): ou vê a marca, ou o laço abaixo vê o pc dele e apaga */
    __atomic_store_n(&b->dead, 1, __ATOMIC_SEQ_CST);
    J.ninval++;
    hash_remove(b);
    for (jlink *l = b->in; l; l = l->next) __atomic_store_n((a64_u32 *)l->site, 0u, __ATOMIC_RELEASE);
    b->in = NULL;
    for (jthr *t = J.threads; t; t = t->next) {
        jc_ent *e = &t->jc[hjc(b->pc)];
        /* pc publicado por último: quem leu o ponteiro de código confere pc de novo antes de saltar */
        if (__atomic_load_n(&e->pc, __ATOMIC_RELAXED) == b->pc)
            __atomic_store_n(&e->pc, ~0ull, __ATOMIC_RELEASE);
    }
}

#define PGI(b, p) ((b)->npg > 1 && (b)->pg[1] == (p)->page ? 1 : 0)
static void unprotect_if_empty(jpage *p) {  /* wplock tomada */
    if (!p->wp) return;
    for (jblk *b = p->blocks; b; b = b->pgnext[PGI(b, p)]) if (!b->dead) return;
    host_wprotect(p->page, 0);
    p->wp = 0;
}

static void inval_page(jpage *p, a64_u64 lo, a64_u64 hi) {   /* J.lock e wplock tomadas */
    jblk **pp = &p->blocks;
    while (*pp) {
        jblk *b = *pp;
        if (!b->dead && b->lo < hi && b->hi > lo) kill_block(b);
        if (b->dead) *pp = b->pgnext[PGI(b, p)]; else pp = &b->pgnext[PGI(b, p)];
    }
}

static void process_pending(void) {         /* J.lock tomada */
    if (!__atomic_exchange_n(&J.pending, 0, __ATOMIC_ACQ_REL)) return;
    lk(&J.wplock);
    for (unsigned i = 0; i < (1u << PGH_BITS); i++)
        for (jpage *p = J.pgh[i]; p; p = p->next)
            if (p->pending) {
                p->pending = 0;
                inval_page(p, p->page, p->page + JIT_PAGE);
                if (++p->ninval >= VOLATILE_AFTER && !p->vol) { p->vol = 1; J.nvol++; volset_add(p->page); }
            }
    ulk(&J.wplock);
}

void a64_jit_invalidate(a64_u64 addr, a64_u64 len) {
    if (!J.inited || !len) return;
    a64_u64 lo = addr, hi = addr + len;
    if (hi < lo) hi = ~0ull;
    lk(&J.lock);
    lk(&J.wplock);
    a64_u64 p0 = lo & ~(JIT_PAGE - 1), p1 = (hi - 1) & ~(JIT_PAGE - 1);
    J.ninvcall++;
    J.ninvpages += (p1 - p0) / JIT_PAGE + 1;
    if ((p1 - p0) / JIT_PAGE > (1u << PGH_BITS)) {
        J.ninvbig++;
        for (unsigned i = 0; i < (1u << PGH_BITS); i++)
            for (jpage *p = J.pgh[i]; p; p = p->next)
                if (p->page < hi && p->page + JIT_PAGE > lo) { inval_page(p, lo, hi); unprotect_if_empty(p); }
    } else {
        for (a64_u64 pg = p0;; pg += JIT_PAGE) {
            jpage *p = page_find(pg);
            if (p) { inval_page(p, lo, hi); unprotect_if_empty(p); }
            if (pg == p1) break;
        }
    }
    ulk(&J.wplock);
    jit_share_invalidate(lo, hi);
    /* os blocos já estão mortos e os pc do cache em ~0. A barreira e o chute acontecem antes de
     * soltar J.lock: a thread que acordar não traduz o intervalo velho. */
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    kick_all();
    ulk(&J.lock);
}

/* escrita numa página que o JIT protegeu: devolve true se a falha era nossa (refazer a escrita).
 * Não toma J.lock (pode vir de dentro do código gerado durante um esvaziamento): só devolve a
 * escrita e agenda a invalidação, que o despachante faz; as threads são expulsas do código. */
bool a64_jit_write_fault(a64_u64 addr) {
    if (!J.inited) return false;
    a64_u64 pg = addr & ~(JIT_PAGE - 1);
    lk(&J.wplock);
    jpage *p = page_find(pg);
    bool ours = false;
    if (p && p->wp) {
        host_wprotect(pg, 0);
        p->wp = 0;
        p->pending = 1;
        __atomic_store_n(&J.pending, 1, __ATOMIC_RELEASE);
        J.nwfault++;
        ours = true;
    } else if (p && p->wp_ever && host_wprotect(pg, 2)) {
        ours = true;                            /* outra thread já devolveu a escrita */
    }
    ulk(&J.wplock);
    if (ours) kick_all();
    return ours;
}

/* ---------------------------------------------------------------------------------------------
 * Esvaziamento total (cache cheio). J.lock tomada; a thread que chama está fora do código.
 * ------------------------------------------------------------------------------------------- */
static void reset_tables(void);
static void flush_all(jthr *self) {
    __atomic_store_n(&J.flush_active, 1, __ATOMIC_SEQ_CST);
    kick_all();
    for (jthr *t = J.threads; t; t = t->next)
        if (t != self) for (a64_u32 n = 0; __atomic_load_n(&t->in_jit, __ATOMIC_SEQ_CST);) a64_host_spin(n++);
    lk(&J.wplock);
    for (unsigned i = 0; i < (1u << PGH_BITS); i++)
        for (jpage *p = J.pgh[i]; p; p = p->next) if (p->wp) host_wprotect(p->page, 0);
    reset_tables();
    ulk(&J.wplock);
    for (jthr *t = J.threads; t; t = t->next) {
        jc_clear(t);
        if (t->cpu) __atomic_store_n(stop_hi(t->cpu), 0, __ATOMIC_SEQ_CST);
    }
    J.nflush++;
    __atomic_store_n(&J.flush_active, 0, __ATOMIC_SEQ_CST);
}

static void reset_tables(void) {
    J.code_ptr = J.code_start;
    J.data_ptr = J.data_base;
    __builtin_memset(J.hash, 0, sizeof(jblk *) << HASH_BITS);
    __builtin_memset(J.pgh, 0, sizeof(jpage *) << PGH_BITS);
    __atomic_store_n(&J.nblk, 0, __ATOMIC_RELEASE);
    J.pending = 0;
}

/* ---------------------------------------------------------------------------------------------
 * Stubs comuns e inicialização
 * ------------------------------------------------------------------------------------------- */
static void gen_stubs(xb *b) {
    a64_u8 *enter = b->p;
#ifdef _WIN32
    static const int sv[] = { XBX, XBP, XDI, XSI, X12, X13, X14, X15 };
    const int nsv = 8, frame = 40, a0 = XCX, a1 = XDX;
#else
    static const int sv[] = { XBX, XBP, X12, X13, X14, X15 };
    const int nsv = 6, frame = 8, a0 = XDI, a1 = XSI;
#endif
    for (int i = 0; i < nsv; i++) x_push(b, sv[i]);
    x_alu_ri(b, 1, A_SUB, XR(XSP), frame);
    x_mov_rr(b, 1, RCPU, a0);
    x_mov_rm(b, 1, XAX, XM(a0, OFF_JIT));
    x_mov_mr(b, 1, XM(XAX, OFF_THR_SAVED_RSP), XSP);
    x_jmp_r(b, a1);

    /* g_exit: eax = código */
    jit_g.g_exit = b->p;
    x_alu_ri(b, 1, A_ADD, XR(XSP), frame);
    for (int i = nsv - 1; i >= 0; i--) x_pop(b, sv[i]);
    x_ret(b);

    /* g_link: rdx = campo rel32 do salto a encadear; c->pc = alvo */
    jit_g.g_link = b->p;
    x_mov_rm(b, 1, XCX, XM(RCPU, OFF_JIT));
    x_mov_mr(b, 1, XM(XCX, OFF_THR_LINK), XDX);
    x_mov_ri(b, XAX, JX_LINK);
    x_jmp_to(b, jit_g.g_exit);

    /* g_ind_pc: alvo em c->pc; g_ind: alvo em rax */
    jit_g.g_ind_pc = b->p;
    x_mov_rm(b, 1, XAX, XM(RCPU, OFF_PC));
    jit_g.g_ind = b->p;
    x_alu_ri(b, 1, A_CMP, XM(RCPU, OFF_STOP), 0);
    a64_u8 *j1 = x_jcc32(b, CC_NE);
    x_mov_rm(b, 1, XCX, XM(RCPU, OFF_JC));
    x_mov_rr(b, 0, XDX, XAX);
    x_shift_ri(b, 0, S_SHR, XDX, 2);
    x_alu_ri(b, 0, A_AND, XR(XDX), (1 << JIT_JC_BITS) - 1);
    x_shift_ri(b, 0, S_SHL, XDX, 4);
    x_alu_rm(b, 1, A_CMP, XAX, XMI(XCX, XDX, 0, 0));
    a64_u8 *j2 = x_jcc32(b, CC_NE);
    x_mov_rm(b, 1, XSI, XMI(XCX, XDX, 0, 8));          /* lê o código e só então confere o pc de novo */
    x_alu_rm(b, 1, A_CMP, XAX, XMI(XCX, XDX, 0, 0));
    a64_u8 *j3 = x_jcc32(b, CC_NE);
    x_jmp_r(b, XSI);
    x_patch32(j1, b->p);
    x_patch32(j2, b->p);
    x_patch32(j3, b->p);
    x_mov_mr(b, 1, XM(RCPU, OFF_PC), XAX);
    x_mov_ri(b, XAX, JX_IND);
    x_jmp_to(b, jit_g.g_exit);

    /* g_hexit: eax = retorno != 0 do helper do interpretador (1 = desvio, >= 2 = saída) */
    jit_g.g_hexit = b->p;
    x_alu_ri(b, 0, A_CMP, XR(XAX), 1);
    x_jcc_to(b, CC_E, jit_g.g_ind_pc);
    x_jmp_to(b, jit_g.g_exit);

    J.enter = (int (*)(a64_cpu *, void *))(void *)enter;
}

#ifdef _WIN32
static LONG CALLBACK jit_veh(EXCEPTION_POINTERS *e) {
    EXCEPTION_RECORD *r = e->ExceptionRecord;
    if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2 && r->ExceptionInformation[0] == 1
        && a64_jit_write_fault((a64_u64)r->ExceptionInformation[1]))
        return EXCEPTION_CONTINUE_EXECUTION;
    return EXCEPTION_CONTINUE_SEARCH;
}
#endif

/* variáveis de ambiente de diagnóstico: só nos harnesses de host (Windows e o a64host do Linux,
 * que compila com A64_HOST_TOOL); o a64rt do mOS não tem getenv aqui */
#if defined(_WIN32) || defined(A64_HOST_TOOL)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void jit_atexit(void) {
    for (int i = 0; i < 128; i++) if (J.nret[i]) fprintf(stderr, "[jit] saida %d: %llu\n", i, (unsigned long long)J.nret[i]);
    fprintf(stderr, "[jit] blocos=%llu esvaziamentos=%llu codigo=%llu bytes falhas_escrita=%llu invalidados=%llu volateis=%llu stale=%llu cache=%llu KiB hash=%u\n",
            (unsigned long long)J.ntrans, (unsigned long long)J.nflush, (unsigned long long)(J.code_ptr - J.code_start),
            (unsigned long long)J.nwfault, (unsigned long long)J.ninval, (unsigned long long)J.nvol, (unsigned long long)J.nstale,
            (unsigned long long)(J.code_size >> 10), J.hash_bits);
}
static void fbs_line(a64_u32 key, a64_u64 n, void *arg) { (void)arg; fprintf(stderr, "[jit] interp %08x x %llu\n", key, (unsigned long long)n); }
static void fbs_print(void) { const char *m = getenv("A64JIT_FBSTAT_MAX"); a64_jit_fbstat_dump(fbs_line, NULL, m ? atoi(m) : 60); }
static int env_lzcnt = -1;          /* A64JIT_LZCNT=0/1 força a CLZ sem/com LZCNT (o Rosetta 2 executa LZCNT sem anunciar) */
static int env_nehalem;             /* A64JIT_CPU=nehalem: só os recursos do -cpu Nehalem-v2 do qemu-mac.sh */
static void jit_env(void) {
    const char *s;
    if ((s = getenv("A64JIT_LZCNT")) && (*s == '0' || *s == '1')) env_lzcnt = *s - '0';
    /* A64JIT_LZCNT=bsr: o JIT de antes do emit_clz no TCG do Nehalem (lzcnt sem CPUID, executado como bsr).
     * Só para provar que um teste pega o erro; nunca é o padrão. */
    if ((s = getenv("A64JIT_LZCNT")) && !strcmp(s, "bsr")) env_lzcnt = 2;
    if ((s = getenv("A64JIT_CPU")) && !strcmp(s, "nehalem")) env_nehalem = 1;
    if ((s = getenv("A64JIT_NONATIVE")) && *s == '1') jit_g.nonative = 1;
    if ((s = getenv("A64JIT_MAXINSNS"))) jit_g.maxinsns = atoi(s);
    if ((s = getenv("A64JIT_NOWP")) && *s == '1') jit_g.nowp = 1;
    if ((s = getenv("A64JIT_NORAS")) && *s == '1') jit_g.noras = 1;
    if ((s = getenv("A64JIT_FBSTAT")) && *s == '1') { fbs_on = 1; atexit(fbs_print); }
    if ((s = getenv("A64JIT_FBLOG")) && *s == '1') jit_g.fblog = 1;
    if ((s = getenv("A64JIT_STATS")) && *s == '1') atexit(jit_atexit);
}
#else
static const int env_lzcnt = -1, env_nehalem = 0;
static void jit_env(void) {}
#endif

/* RAM livre em bytes para o teto do cache (0 = não sei: fica o máximo). No mOS o a64rt dá a de verdade
 * (SYS_VMCTL MOS_VM_STATS); nos harnesses de host, A64JIT_LIVRE_MIB simula uma máquina pequena. */
#if defined(_WIN32) || defined(A64_HOST_TOOL)
static a64_u64 mem_livre(void) { const char *s = getenv("A64JIT_LIVRE_MIB"); return s ? (a64_u64)strtoull(s, NULL, 10) << 20 : 0; }
#else
__attribute__((weak)) a64_u64 a64_host_mem_livre(void) { return 0; }
static a64_u64 mem_livre(void) { return a64_host_mem_livre(); }
#endif

static void jit_cpuid(void) {
    unsigned a, b, c, d;
    __asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1), "c"(0));
    jit_g.ssse3 = (c >> 9) & 1;
    jit_g.sse41 = (c >> 19) & 1;
    jit_g.sse42 = (c >> 20) & 1;
    jit_g.fma = (c >> 12) & 1;
    jit_g.aes = (c >> 25) & 1;
    jit_g.pclmul = (c >> 1) & 1;
    jit_g.f16c = (c >> 29) & 1;
    /* VEX (AVX/FMA3/F16C/AVX2) só se o SO habilitou o estado AVX (OSXSAVE e XCR0 bits 1 e 2) */
    int avx = 0;
    if (((c >> 27) & 1) && ((c >> 28) & 1)) {
        unsigned lo, hi;
        __asm__ volatile("xgetbv" : "=a"(lo), "=d"(hi) : "c"(0));
        avx = (lo & 6) == 6;
        (void)hi;
    }
    if (!avx) { jit_g.fma = 0; jit_g.f16c = 0; }
    __asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(7), "c"(0));
    jit_g.avx2 = avx && ((b >> 5) & 1);
    /* LZCNT é do ABM, não do BMI1: o -cpu Nehalem-v2 do qemu-mac.sh não tem, e lá o TCG executa F3 0F BD como BSR */
    __asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(0x80000000u), "c"(0));
    jit_g.lzcnt = 0;
    if (a >= 0x80000001u) {
        __asm__ volatile("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(0x80000001u), "c"(0));
        jit_g.lzcnt = (c >> 5) & 1;
    }
    if (env_nehalem) {                  /* SSE2..SSE4.2, POPCNT e CX16; sem AES, PCLMUL, AVX/FMA/F16C/AVX2 e ABM */
        jit_g.aes = jit_g.pclmul = jit_g.fma = jit_g.f16c = jit_g.avx2 = jit_g.lzcnt = 0;
    }
    if (env_lzcnt >= 0) jit_g.lzcnt = env_lzcnt;
    (void)a; (void)b; (void)d;
}

static jlock init_lock;
static void jit_init(void) {
    if (J.inited) return;
    lk(&init_lock);
    if (!J.inited) {
        jit_env();
#ifdef A64_JIT_CODE_KIB                 /* só para testar o esvaziamento (tools/a64-linux.sh jitcache) */
        J.code_size = (a64_u64)A64_JIT_CODE_KIB << 10;
#else
        J.code_size = a64_jit_teto_mib(mem_livre(), A64_JIT_CODE_MIB) << 20;
#endif
        J.max_blks = (a64_u32)(J.code_size / 128);
        J.hash_bits = a64_jit_hash_bits(J.code_size);
        J.code_base = host_alloc(CODE_SIZE);
        J.data_base = host_alloc(DATA_SIZE);
        a64_u8 *fixed = host_alloc((sizeof(jblk *) << HASH_BITS) + (sizeof(jpage *) << PGH_BITS) + sizeof(jblk *) * (a64_u64)MAX_BLKS);
        if (!J.code_base || !J.data_base || !fixed) { ulk(&init_lock); return; }
        J.hash = (jblk **)fixed;
        J.pgh = (jpage **)(fixed + (sizeof(jblk *) << HASH_BITS));
        J.order = (jblk **)(fixed + (sizeof(jblk *) << HASH_BITS) + (sizeof(jpage *) << PGH_BITS));
        J.data_end = J.data_base + DATA_SIZE;
        J.code_end = J.code_base + CODE_SIZE;
        jit_g.helpers = (void **)J.code_base;
        jit_g.helpers[JH_INTERP] = (void *)jit_h_interp;
        jit_g.helpers[JH_EXEC] = (void *)jit_h_exec;
        xb b = { J.code_base + 8 * JH_COUNT, J.code_end, 0 };
        jit_cpuid();
        gen_stubs(&b);
        J.code_start = (a64_u8 *)(((uintptr_t)b.p + 63) & ~(uintptr_t)63);
        reset_tables();
#ifdef _WIN32
        AddVectoredExceptionHandler(1, jit_veh);
#endif
        __atomic_store_n(&J.inited, 1, __ATOMIC_RELEASE);
    }
    ulk(&init_lock);
}

/* ---------------------------------------------------------------------------------------------
 * Helper do fallback: executa UMA instrução no interpretador com o estado sincronizado.
 * Devolve 0 = seguir, 1 = desviou (c->pc), >= 2 = saída A64_EXIT_* (já com o pc do contrato).
 * ------------------------------------------------------------------------------------------- */
/* estatística das instruções que o código gerado manda ao interpretador (para priorizar emissão
 * nativa). Chave = palavra sem os campos de registrador (bits 20:16 e 9:0); tabela aberta. */
#define FBS_N 8192
static struct { volatile a64_u32 key; volatile a64_u64 n; } fbs[FBS_N];
static void fbs_count(a64_u32 insn) {
    /* chave = palavra sem os registradores; nos grupos em que 20:16 é opcode (FP↔inteiro, FP de 1
     * fonte, 2misc/across do AdvSIMD) esses bits ficam */
    a64_u32 msk = 0xFFE0FC00u;
    if (((insn >> 25) & 7) == 7 && (insn & (1u << 21)) && (((insn & 0x7F20FC00u) == 0x1E200000u) || ((insn & 0x5F207C00u) == 0x1E204000u) || ((insn & 0x0C00u) == 0x0800u)))
        msk = 0xFFFFFC00u;
    a64_u32 k = (insn & msk) | 1u;                  /* | 1: chave nunca é 0 */
    a64_u32 h = (k ^ (k >> 13) ^ (k >> 21)) & (FBS_N - 1);
    for (int i = 0; i < 64; i++, h = (h + 1) & (FBS_N - 1)) {
        a64_u32 cur = fbs[h].key;
        if (!cur) {
            a64_u32 z = 0;
            if (!__atomic_compare_exchange_n(&fbs[h].key, &z, k, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED) && z != k) continue;
            cur = k;
        }
        if (cur == k) { __atomic_fetch_add(&fbs[h].n, 1, __ATOMIC_RELAXED); return; }
    }
}
void a64_jit_fbstat(int on) { fbs_on = on; }
/* chama out(chave, contagem) para as 'max' classes mais executadas, em ordem decrescente */
void a64_jit_fbstat_dump(void (*out)(a64_u32 key, a64_u64 count, void *arg), void *arg, int max) {
    static a64_u8 used[FBS_N];
    __builtin_memset(used, 0, sizeof used);
    for (int k = 0; k < max; k++) {
        int best = -1;
        for (int i = 0; i < FBS_N; i++)
            if (fbs[i].key && !used[i] && (best < 0 || fbs[i].n > fbs[best].n)) best = i;
        if (best < 0) break;
        used[best] = 1;
        out(fbs[best].key & ~1u, fbs[best].n, arg);
    }
}

/* chamada leve (SIMD/FP que não toca GPR escrito nem NZCV): conta na estatística e executa */
int jit_h_exec(a64_cpu *c, a64_u32 insn) {
    if (__builtin_expect(fbs_on | prof_on, 0)) {
        if (fbs_on) fbs_count(insn);
        if (prof_on) __atomic_fetch_add(&J.nh_exec, 1, __ATOMIC_RELAXED);
    }
    return a64_interp_exec(c, insn);
}
int jit_h_interp(a64_cpu *c, a64_u32 insn) {
    if (__builtin_expect(fbs_on | prof_on, 0)) {
        if (fbs_on) fbs_count(insn);
        if (prof_on) __atomic_fetch_add(&J.nh_interp, 1, __ATOMIC_RELAXED);
    }
    c->nzcv = jit_x86_to_nzcv(JIT_F(c));
    int r = a64_interp_exec(c, insn);
    JIT_F(c) = jit_nzcv_to_x86(c->nzcv);
    if (r == A64_NEXT) return 0;
    if (r == A64_BRANCH) return 1;
    c->exit_reason = (a64_u32)r;
    c->exit_insn = insn;
    if (r == A64_EXIT_SVC || r == A64_EXIT_YIELD || r == A64_EXIT_ICACHE) c->pc += 4;
    return r;
}

/* ---------------------------------------------------------------------------------------------
 * Tradução sob a trava
 * ------------------------------------------------------------------------------------------- */
static void page_ro(jpage *p, a64_u64 pg) {
    a64_u64 id = 0, off = 0;
    if (!p || p->ro_state) return;
    if (a64_host_ro_file(pg, &id, &off) && id) {
        p->ro_state = 1;
        p->file_id = id;
        p->file_off = off;
    } else p->ro_state = 2;
}

/* bloco vindo do cache compartilhado: cópia na arena local (RX). A tabela compartilhada fica só dados. */
static jblk *install_shared(jpage *p, a64_u64 pc, a64_u64 pg, const a64_u8 *code, a64_u32 len, a64_u32 glen) {
    a64_u8 *dst, *lim;
    jblk *b;
    if (!p || J.nblk >= MAX_BLKS || !len || !glen) return NULL;
    b = jit_data_alloc(sizeof *b);
    jit_code_space(&dst, &lim);
    if (!b || !dst || (a64_u64)(lim - dst) < len) return NULL;
    __builtin_memcpy(dst, code, len);
    jit_code_commit(dst + len);
    __builtin_memset(b, 0, sizeof *b);
    b->pc = pc;
    b->end = pc + glen;
    b->lo = pc;
    b->hi = pc + glen;
    b->code = dst;
    b->len = len;
    J.order[J.nblk] = b;
    __atomic_store_n(&J.nblk, J.nblk + 1, __ATOMIC_RELEASE);
    b->npg = 1;
    b->pg[0] = pg;
    b->pgnext[0] = p->blocks;
    p->blocks = b;
    return b;                                   /* hash_insert depois da proteção (get_block) */
}

static jblk *get_block(jthr *self, a64_u64 pc) {   /* J.lock tomada */
    jblk *b = hash_find(pc);
    if (b) return b;
    a64_u64 pg = pc & ~(JIT_PAGE - 1);
    lk(&J.wplock);
    jpage *p = page_get(pg);
    int vol = p ? p->vol : 0;
    ulk(&J.wplock);
    page_ro(p, pg);
    if (p && p->ro_state == 1 && !vol) {
        a64_u8 tmp[JIT_SHARE_HOST];
        a64_u32 glen = 0, hlen = 0;
        a64_u64 eh = 0;
        a64_u64 off = p->file_off + (pc - pg);
        if (jit_share_peek(p->file_id, off, pc, &glen, &eh, tmp, sizeof tmp, &hlen) && glen && glen <= 4096 &&
            eh == jit_share_hash((const void *)(uintptr_t)pc, glen)) {
            lk(&J.wplock);
            b = install_shared(p, pc, pg, tmp, hlen, glen);
            if (b && !p->wp && !jit_g.nowp) {
                p->wp = host_wprotect(pg, 1);
                if (p->wp) p->wp_ever = 1;
            }
            ulk(&J.wplock);
            if (b) { hash_insert(b); J.ntrans++; return b; }
        }
    }
    b = (p && J.nblk < MAX_BLKS) ? jit_translate(pc, vol) : NULL;
    if (!b) {
        flush_all(self);
        lk(&J.wplock);
        p = page_get(pg);
        ulk(&J.wplock);
        b = p ? jit_translate(pc, 0) : NULL;
        if (!b) return NULL;
        vol = 0;
    }
    J.ntrans++;
    J.order[J.nblk] = b;
    __atomic_store_n(&J.nblk, J.nblk + 1, __ATOMIC_RELEASE);
    lk(&J.wplock);
    b->npg = 1;
    b->pg[0] = pg;
    b->pgnext[0] = p->blocks;
    p->blocks = b;
    if (!vol && !p->wp && !jit_g.nowp) {
        p->wp = host_wprotect(pg, 1);
        if (p->wp) p->wp_ever = 1;
    }
    a64_u64 pg2 = (b->end - 1) & ~(JIT_PAGE - 1);       /* última instrução atravessa a página */
    if (pg2 != pg) {
        jpage *p2 = page_get(pg2);
        if (p2) { b->pg[1] = pg2; b->npg = 2; b->pgnext[1] = p2->blocks; p2->blocks = b; }
    }
    ulk(&J.wplock);
    hash_insert(b);                             /* visível sem trava só com a página já protegida */
    if (b && p && p->ro_state == 1 && b->len && b->len <= JIT_SHARE_HOST && b->end > b->pc && b->end - b->pc <= 4096)
        jit_share_publish(p->file_id, p->file_off + (b->pc - pg), b->pc,
                          jit_share_hash((const void *)(uintptr_t)b->pc, (a64_u32)(b->end - b->pc)),
                          b->code, b->len, (a64_u32)(b->end - b->pc));
    return b;
}

/* ---------------------------------------------------------------------------------------------
 * Despachante
 * ------------------------------------------------------------------------------------------- */
/* lê 4 bytes do código guest de verdade (o compilador não pode descartar): uma falha aqui é a
 * falha de busca em pc, com o estado já consistente */
static inline void jit_probe(a64_u64 pc) {
    a64_u32 v;
    __asm__ volatile("movl (%1), %0" : "=r"(v) : "r"((uintptr_t)pc) : "memory");
    (void)v;
}

static int jit_loop(a64_cpu *c, jthr *t);
int a64_jit_run(a64_cpu *c) {
    jit_init();
    jthr *t = J.inited ? thr_get(c) : NULL;
    if (!t) return a64_interp_run(c, 0);
    JIT_F(c) = jit_nzcv_to_x86(c->nzcv);
    t->in_run = 1;
    int r = jit_loop(c, t);
    t->in_run = 0;
    return r;
}

static int jit_loop(a64_cpu *c, jthr *t) {
    for (;;) {
        if (__builtin_expect(*stop_lo(c), 0)) {
            *stop_lo(c) = 0;
            c->nzcv = jit_x86_to_nzcv(JIT_F(c));
            c->exit_reason = A64_EXIT_STOP;
            return A64_EXIT_STOP;
        }
        __atomic_store_n(&t->in_jit, 1, __ATOMIC_SEQ_CST);
        if (__builtin_expect(__atomic_load_n(&J.flush_active, __ATOMIC_ACQUIRE)
                              || __atomic_load_n(&J.pending, __ATOMIC_ACQUIRE)
                              || __atomic_load_n(stop_hi(c), __ATOMIC_ACQUIRE), 0)) {
            __atomic_store_n(&t->in_jit, 0, __ATOMIC_SEQ_CST);
            for (a64_u32 n = 0; __atomic_load_n(&J.flush_active, __ATOMIC_SEQ_CST);) a64_host_spin(n++);
            if (J.pending) { lk(&J.lock); process_pending(); ulk(&J.lock); }
            if (!J.flush_active) __atomic_store_n(stop_hi(c), 0, __ATOMIC_SEQ_CST);
            continue;
        }
        jc_ent *e = &t->jc[hjc(c->pc)];
        a64_u64 jpc = __atomic_load_n(&e->pc, __ATOMIC_ACQUIRE);
        void *code = NULL;
        if (jpc == c->pc) {
            code = __atomic_load_n(&e->code, __ATOMIC_ACQUIRE);
            if (__atomic_load_n(&e->pc, __ATOMIC_ACQUIRE) != c->pc) code = NULL;
        }
        if (!code) {
            /* bloco já traduzido (por outra thread, ou que saiu do jc por colisão): sem J.lock. Enquanto uma thread
             * traduz com a trava, as outras seguem nos blocos que já existem em vez de girar em lk(&J.lock). */
            jblk *fb = hash_find_lf(c->pc);
            if (fb) {
                __atomic_store_n(&e->code, fb->code, __ATOMIC_RELAXED);
                __atomic_store_n(&e->pc, c->pc, __ATOMIC_RELEASE);
                __atomic_thread_fence(__ATOMIC_SEQ_CST);
                if (!__atomic_load_n(&fb->dead, __ATOMIC_ACQUIRE)) { J.nfast++; continue; }
                a64_u64 me = c->pc;
                __atomic_compare_exchange_n(&e->pc, &me, ~0ull, 0, __ATOMIC_RELEASE, __ATOMIC_RELAXED);
            }
            __atomic_store_n(&t->in_jit, 0, __ATOMIC_SEQ_CST);
            a64_u64 pc = c->pc;
            jit_probe(pc);                      /* falha de busca aqui: estado já consistente (pc = alvo) */
            lk(&J.lock);
            t->translating = 1;
            jblk *b = get_block(t, pc);
            t->translating = 0;
            if (b) {
                __atomic_store_n(&e->code, b->code, __ATOMIC_RELAXED);
                __atomic_store_n(&e->pc, pc, __ATOMIC_RELEASE);
            }
            ulk(&J.lock);
            if (!b) { J.ninterp_run++; c->nzcv = jit_x86_to_nzcv(JIT_F(c)); return a64_interp_run(c, 0); }
            continue;                           /* volta ao topo: in_jit e pedidos conferidos de novo */
        }
        int r = J.enter(c, code);
        /* fora do código gerado o rsp guardado não vale: as chamadas daqui em diante (sonda, tradução, invalidação,
         * interpretador) reusam essa pilha, e um a64_jit_unwind para lá voltaria a um g_exit com lixo nos registradores
         * salvos e no endereço de retorno. Com 0, uma falta no despachante sai pelo a64_jit_abort (longjmp do runtime). */
        t->saved_rsp = 0;
        J.nret[r & 127]++;
        __atomic_store_n(&t->in_jit, 0, __ATOMIC_SEQ_CST);
        switch (r) {
        case JX_LINK: {
            jit_probe(c->pc);                   /* sonda fora da trava: falha aqui = busca em c->pc */
            /* trava ocupada (outra thread traduzindo): não espera para remendar o elo. O topo do laço acha o destino
             * sem trava se ele já existe; o elo fica para a próxima passagem por este ponto de saída. */
            if (!trylk(&J.lock)) { J.nlinkskip++; break; }
            a64_u8 *site = (a64_u8 *)(uintptr_t)t->link_site;
            jblk *src = block_by_host(site);
            a64_u64 gen = J.nflush;
            t->translating = 1;
            jblk *dst = get_block(t, c->pc);
            t->translating = 0;
            if (dst && src && gen == J.nflush && !src->dead && !dst->dead) {
                jlink *l = jit_data_alloc(sizeof *l);
                if (l) {
                    l->site = site;
                    l->next = dst->in;
                    dst->in = l;
                    __atomic_store_n((int32_t *)site, (int32_t)(dst->code - (site + 4)), __ATOMIC_RELEASE);
                }
            }
            if (dst) {
                jc_ent *f = &t->jc[hjc(dst->pc)];
                __atomic_store_n(&f->code, dst->code, __ATOMIC_RELAXED);
                __atomic_store_n(&f->pc, dst->pc, __ATOMIC_RELEASE);
            }
            ulk(&J.lock);
            break;
        }
        case JX_IND:
            break;
        case JX_STALE:
            J.nstale++;
            a64_jit_invalidate(c->pc, 4);
            break;
        case JX_UNWIND:
            JIT_F(c) = jit_nzcv_to_x86(c->nzcv);
            if (t->unwind_code == A64_NEXT) break;
            c->exit_reason = (a64_u32)t->unwind_code;
            return t->unwind_code;
        case A64_EXIT_ICACHE:
            a64_jit_invalidate(c->exit_info & ~63ull, 64);
            break;
        case A64_EXIT_YIELD:
            a64_host_yield(c);
            break;
        default:
            c->nzcv = jit_x86_to_nzcv(JIT_F(c));
            return r;
        }
    }
}

/* ---------------------------------------------------------------------------------------------
 * Recuperação de estado numa falha dentro do código gerado
 * ------------------------------------------------------------------------------------------- */
/* falha lendo código guest dentro do tradutor (ex.: munmap concorrente): nada foi publicado
 * ainda (código não comitado, bloco fora das tabelas), então basta soltar a trava */
static void drop_translate_lock(jthr *t) {
    if (t && t->translating) { t->translating = 0; ulk(&J.lock); }
}
bool a64_jit_recover(a64_cpu *c, const a64_hostctx *h) {
    if (!J.inited) return false;
    jthr *t = (jthr *)c->jit;
    const a64_u8 *rip = (const a64_u8 *)(uintptr_t)h->rip;
    drop_translate_lock(t);
    jblk *b = (rip >= J.code_start && rip < J.code_end) ? block_by_host(rip) : NULL;
    if (!b) {
        /* fora dos blocos: helper do interpretador (estado já sincronizado em c) ou despachante */
        if (t && t->in_run) c->nzcv = jit_x86_to_nzcv(JIT_F(c));
        if (t) __atomic_store_n(&t->in_jit, 0, __ATOMIC_SEQ_CST);
        return false;
    }
    a64_u32 off = (a64_u32)(rip - b->code);
    const jfp *f = NULL;
    for (a64_u32 i = 0; i < b->nfp && b->fp[i].off <= off; i++) f = &b->fp[i];
    if (!f) {                                   /* entrada do bloco (autoconferência): tudo na memória */
        c->pc = b->pc;
        c->nzcv = jit_x86_to_nzcv(JIT_F(c));
    } else {
        c->pc = f->gpc;
        for (int r = 0; r < 16; r++) if (f->map[r] != 0xFF) c->x[f->map[r]] = h->gpr[r];
        int fe = f->fl & 3;
        if (fe) c->nzcv = jit_rflags_to_nzcv(h->rflags, fe == 2);
        else c->nzcv = jit_x86_to_nzcv(JIT_F(c));
    }
    JIT_F(c) = jit_nzcv_to_x86(c->nzcv);
    if (t) __atomic_store_n(&t->in_jit, 0, __ATOMIC_SEQ_CST);
    return true;
}

bool a64_jit_unwind(a64_cpu *c, a64_hostctx *h, int code) {
    jthr *t = (jthr *)c->jit;
    if (!J.inited || !t || !t->saved_rsp) return false;
    h->gpr[XSP] = t->saved_rsp;
    h->gpr[XAX] = JX_UNWIND;
    h->rip = (a64_u64)(uintptr_t)jit_g.g_exit;
    t->unwind_code = code;
    return true;
}

/* perfil por amostragem: a thread dona de c está parada; só leitura. O bloco pode ter morrido ou vindo de um
 * esvaziamento concorrente: os ponteiros são conferidos contra as arenas antes de seguir. */
int a64_jit_where(a64_cpu *c, a64_u64 rip, a64_u64 *gpc) {
    if (!J.inited) return A64_JW_FORA;
    const a64_u8 *a = (const a64_u8 *)(uintptr_t)rip;
    jthr *t = c ? (jthr *)c->jit : NULL;
    if (a < J.code_base || a >= J.code_end) return t && t->translating ? A64_JW_TRADUZ : A64_JW_FORA;
    jblk *b = a >= J.code_start ? block_by_host(a) : NULL;
    if (!b) return A64_JW_STUB;
    a64_u64 pc = b->pc;
    const jfp *fp = b->fp;
    a64_u32 nfp = b->nfp, off = (a64_u32)(a - b->code);
    if (fp && nfp && nfp < 4096 && (const a64_u8 *)fp >= J.data_base && (const a64_u8 *)(fp + nfp) <= J.data_end)
        for (a64_u32 i = 0; i < nfp && fp[i].off <= off; i++) pc = fp[i].gpc;
    if (gpc) *gpc = pc;
    return A64_JW_BLOCO;
}

void a64_jit_prof(int on) { prof_on = on; }

void a64_jit_counters_get(a64_jit_counters *o) {
    __builtin_memset(o, 0, sizeof *o);
    o->ntrans = J.ntrans; o->nflush = J.nflush; o->nwfault = J.nwfault; o->ninval = J.ninval; o->nvol = J.nvol;
    o->nstale = J.nstale; o->ninvcall = J.ninvcall; o->ninvpages = J.ninvpages; o->ninvbig = J.ninvbig;
    o->code_bytes = J.inited ? (a64_u64)(J.code_ptr - J.code_start) : 0;
    o->nh_interp = J.nh_interp; o->nh_exec = J.nh_exec; o->ninterp_run = J.ninterp_run;
    o->nlink = J.nret[JX_LINK]; o->nind = J.nret[JX_IND & 127]; o->nicache = J.nret[A64_EXIT_ICACHE & 127];
    o->nfast = J.nfast; o->nlinkskip = J.nlinkskip;
}

void a64_jit_stats(a64_u64 *ntrans, a64_u64 *nflush, a64_u64 *code_bytes) {
    if (ntrans) *ntrans = J.ntrans;
    if (nflush) *nflush = J.nflush;
    if (code_bytes) *code_bytes = J.inited ? (a64_u64)(J.code_ptr - J.code_start) : 0;
}

/* o runtime abandonou a64_jit_run por longjmp (depois de a64_jit_recover): limpa o estado por
 * thread. Nenhuma trava do JIT fica tomada numa falha do código traduzido nem do helper. */
void a64_jit_abort(a64_cpu *c) {
    jthr *t = (jthr *)c->jit;
    if (!t) return;
    drop_translate_lock(t);
    __atomic_store_n(&t->in_jit, 0, __ATOMIC_SEQ_CST);
    t->in_run = 0;
    t->saved_rsp = 0;
}

/* filho de fork: só sobrou a thread que chamou fork. Travas que outra thread do pai segurava e
 * marcas "dentro do JIT" dela não valem mais; as estruturas dessas threads viram livres (são
 * reaproveitadas). O cache em si fica: as páginas de código guest continuam com PTE_JWP, e a
 * primeira escrita em cada processo vira SIGBUS. Invalidações que o pai ainda não tinha aplicado
 * são feitas agora, senão o filho executaria tradução de bytes que já mudaram. */
void a64_jit_fork_child(a64_cpu *self) {
    J.lock = 0;
    J.wplock = 0;
    init_lock = 0;
    J.flush_active = 0;
    for (jthr *t = J.threads; t; t = t->next) {
        t->saved_rsp = 0;
        t->in_jit = 0;
        t->in_run = 0;
        t->translating = 0;
        if (t->cpu != self || !t->live) {
            if (t->cpu) { t->cpu->jit = NULL; __atomic_store_n(stop_hi(t->cpu), 0, __ATOMIC_RELAXED); }
            t->cpu = NULL;
            t->live = 0;
        }
    }
    if (J.inited && __atomic_load_n(&J.pending, __ATOMIC_ACQUIRE)) {
        lk(&J.lock);
        process_pending();
        ulk(&J.lock);
    }
}

/* consulta sem trava, para o runtime decidir se precisa invalidar depois de uma escrita que não
 * passa pela proteção de página (read() do kernel direto no buffer). true = pode haver tradução
 * no intervalo (resposta conservadora em corrida com tradução/esvaziamento). */
bool a64_jit_has_code(a64_u64 addr, a64_u64 len) {
    if (!J.inited || !len) return false;
    a64_u64 p0 = addr & ~(JIT_PAGE - 1), last = addr + len - 1;
    if (last < addr) last = ~0ull;
    a64_u64 p1 = last & ~(JIT_PAGE - 1);
    if ((p1 - p0) / JIT_PAGE > 64) return true;
    a64_u64 gen = __atomic_load_n(&J.nflush, __ATOMIC_ACQUIRE);
    if (__atomic_load_n(&J.flush_active, __ATOMIC_ACQUIRE)) return true;
    for (a64_u64 pg = p0;; pg += JIT_PAGE) {
        int n = 0;
        for (jpage *p = __atomic_load_n(&J.pgh[hpg(pg)], __ATOMIC_ACQUIRE); p; p = __atomic_load_n(&p->next, __ATOMIC_ACQUIRE)) {
            if (++n > 64) return true;
            if (p->page == pg && __atomic_load_n(&p->blocks, __ATOMIC_ACQUIRE)) return true;
        }
        if (pg == p1) break;
    }
    if (__atomic_load_n(&J.flush_active, __ATOMIC_ACQUIRE) || gen != __atomic_load_n(&J.nflush, __ATOMIC_ACQUIRE)) return true;
    return false;
}
