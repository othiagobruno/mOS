/*
 * mOS — harness do tradutor arm64 no Linux e no macOS (medição e regressão interp × JIT).
 * No macOS só x86_64 (nativo ou Rosetta 2): num processo arm64 do Apple Silicon o cache compartilhado do dyld ocupa
 * 0x180000000..0x2E4000000, justamente as faixas fixas dos testes (FZ_IMG_LO, FZ_CODE_VA).
 * Mesmo contrato de tools/a64test.c: ELF64 AArch64 estático, endereços de tools/a64oracle/fz.h,
 * syscalls svc #0x80 (x16: 1 exit, 4 write, 20 getpid, 0x4000 dump) e svc #0x4001/#0x4002.
 *
 *   a64host [--jit] [--count] [--tempo] [--budget N] [--argv0 NOME] programa.elf [args...]
 *   a64host [--jit] [--budget N] --fuzz lote.bin saida.bin
 *
 * --tempo grava em stderr "tempo_ns <n>" só do a64_run (sem carga do ELF).
 * --count executa no interpretador e grava "insns <n>" (instruções guest arquiteturais).
 * A64HOST_UNWIND=1 (com --jit): a falta do host sai como no rt_host_signal do a64rt (a64_jit_unwind para o g_exit, e
 * o a64_jit_run devolve STOP), não pelo longjmp. A pilha abaixo do rsp da falta é sobrescrita antes da volta (as
 * chamadas do runtime entre a saída de um bloco e a falta já a teriam reusado), e um desenrolar para baixo dela sai 6.
 * Não é flag de produto: o JIT no binário continua o de sempre.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <setjmp.h>
#include <sched.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef __APPLE__
#include <sys/ucontext.h>
#else
#include <ucontext.h>
#endif
#include <unistd.h>
#include <sys/mman.h>
#ifdef __APPLE__
#include <mach/mach.h>
#include <mach/mach_vm.h>
#endif
#include "../userland/a64/a64.h"
#include "../userland/a64/a64_xmon.h"
#include "a64oracle/fz.h"

static int g_trace, g_count, g_tempo;
static a64_cpu *g_cpu;
static sigjmp_buf g_jb;
static volatile sig_atomic_t g_in_guest;
static volatile sig_atomic_t g_faulted;
static volatile a64_u64 g_fault_addr;
static volatile int g_fault_sig;
static int g_unwind_mode;                   /* A64HOST_UNWIND=1 */
static volatile sig_atomic_t g_unwound;     /* a falta saiu por a64_jit_unwind: o a64_jit_run devolveu STOP */

a64_u64 a64_host_cntvct(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    long double s = (long double)ts.tv_sec + (long double)ts.tv_nsec / 1e9L;
    return (a64_u64)(s * (long double)A64_CNTFRQ);
}
void a64_host_icache_inval(a64_cpu *c, a64_u64 addr, a64_u64 len) { (void)c; a64_invalidate(addr, len); }
void a64_host_yield(a64_cpu *c) { (void)c; sched_yield(); }

#ifdef __APPLE__
/* macOS (x86_64 nativo ou Rosetta 2): proteção pela região do Mach, no lugar do /proc/self/maps */
static int page_prot(a64_u64 page, char *perm) {
    mach_vm_address_t a = (mach_vm_address_t)page;
    mach_vm_size_t sz = 0;
    vm_region_basic_info_data_64_t info;
    mach_msg_type_number_t cnt = VM_REGION_BASIC_INFO_COUNT_64;
    mach_port_t obj = MACH_PORT_NULL;
    if (mach_vm_region(mach_task_self(), &a, &sz, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&info, &cnt, &obj) != KERN_SUCCESS)
        return 0;
    if (page < a || page >= a + sz) return 0;
    if (perm) {
        perm[0] = (info.protection & VM_PROT_READ) ? 'r' : '-';
        perm[1] = (info.protection & VM_PROT_WRITE) ? 'w' : '-';
        perm[2] = (info.protection & VM_PROT_EXECUTE) ? 'x' : '-';
        perm[3] = 'p';
        perm[4] = 0;
    }
    return 1;
}
#else
static int page_prot(a64_u64 page, char *perm) {
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f) return 0;
    char line[384];
    int ok = 0;
    while (fgets(line, sizeof line, f)) {
        unsigned long lo, hi;
        char p[8];
        if (sscanf(line, "%lx-%lx %7s", &lo, &hi, p) == 3 && page >= lo && page < hi) {
            if (perm) memcpy(perm, p, 5);
            ok = 1;
            break;
        }
    }
    fclose(f);
    return ok;
}
#endif

void *a64_host_jit_alloc(a64_u64 len) {
    void *p = mmap(NULL, (size_t)len, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    return p == MAP_FAILED ? NULL : p;
}
int a64_host_jit_wprotect(a64_u64 page, int protect) {
    char perm[8];
    if (!page_prot(page, perm)) return 0;
    int wr = perm[1] == 'w';
    if (protect == 2) return wr;
    if (protect) {
        if (!wr) return 0;
        return mprotect((void *)(uintptr_t)page, 4096, PROT_READ) == 0;
    }
    if (wr) return 1;
    return mprotect((void *)(uintptr_t)page, 4096, PROT_READ | PROT_WRITE) == 0;
}

static void dump(const a64_cpu *c) {
    for (int i = 0; i < 31; i++) printf("x%-2d %016llx%s", i, (unsigned long long)c->x[i], (i % 4 == 3) ? "\n" : "  ");
    printf("sp  %016llx\n", (unsigned long long)c->x[31]);
    printf("nzcv %08x fpcr %08x fpsr %08x\n", c->nzcv, c->fpcr, c->fpsr);
    for (int i = 0; i < 32; i++)
        printf("v%-2d %016llx%016llx%s", i, (unsigned long long)c->v[i].d[1], (unsigned long long)c->v[i].d[0], (i % 2 == 1) ? "\n" : "  ");
    fflush(stdout);
}

/* contexto do host para o JIT (só x86_64: o JIT emite código x86) */
#if defined(A64_HAVE_JIT) && defined(__APPLE__)
static void hostctx_from(a64_hostctx *h, ucontext_t *uc) {
    const _STRUCT_X86_THREAD_STATE64 *ss = &uc->uc_mcontext->__ss;
    h->gpr[0] = ss->__rax; h->gpr[1] = ss->__rcx; h->gpr[2] = ss->__rdx; h->gpr[3] = ss->__rbx;
    h->gpr[4] = ss->__rsp; h->gpr[5] = ss->__rbp; h->gpr[6] = ss->__rsi; h->gpr[7] = ss->__rdi;
    h->gpr[8] = ss->__r8; h->gpr[9] = ss->__r9; h->gpr[10] = ss->__r10; h->gpr[11] = ss->__r11;
    h->gpr[12] = ss->__r12; h->gpr[13] = ss->__r13; h->gpr[14] = ss->__r14; h->gpr[15] = ss->__r15;
    h->rip = ss->__rip;
    h->rflags = ss->__rflags;
    memset(h->xmm, 0, sizeof h->xmm);
}
#define HOST_FAULT_ERR(uc) ((unsigned long)(uc)->uc_mcontext->__es.__err)
static void hostctx_set_exit(ucontext_t *uc, const a64_hostctx *h) {   /* o que o rt_host_signal muda no contexto */
    _STRUCT_X86_THREAD_STATE64 *ss = &uc->uc_mcontext->__ss;
    ss->__rsp = h->gpr[4]; ss->__rax = h->gpr[0]; ss->__rip = h->rip;
}
#define HOST_FAULT_RSP(uc) ((a64_u64)(uc)->uc_mcontext->__ss.__rsp)
#elif defined(A64_HAVE_JIT)
static void hostctx_from(a64_hostctx *h, ucontext_t *uc) {
    mcontext_t *mc = &uc->uc_mcontext;
    h->gpr[0] = (a64_u64)mc->gregs[REG_RAX];
    h->gpr[1] = (a64_u64)mc->gregs[REG_RCX];
    h->gpr[2] = (a64_u64)mc->gregs[REG_RDX];
    h->gpr[3] = (a64_u64)mc->gregs[REG_RBX];
    h->gpr[4] = (a64_u64)mc->gregs[REG_RSP];
    h->gpr[5] = (a64_u64)mc->gregs[REG_RBP];
    h->gpr[6] = (a64_u64)mc->gregs[REG_RSI];
    h->gpr[7] = (a64_u64)mc->gregs[REG_RDI];
    h->gpr[8] = (a64_u64)mc->gregs[REG_R8];
    h->gpr[9] = (a64_u64)mc->gregs[REG_R9];
    h->gpr[10] = (a64_u64)mc->gregs[REG_R10];
    h->gpr[11] = (a64_u64)mc->gregs[REG_R11];
    h->gpr[12] = (a64_u64)mc->gregs[REG_R12];
    h->gpr[13] = (a64_u64)mc->gregs[REG_R13];
    h->gpr[14] = (a64_u64)mc->gregs[REG_R14];
    h->gpr[15] = (a64_u64)mc->gregs[REG_R15];
    h->rip = (a64_u64)mc->gregs[REG_RIP];
    h->rflags = (a64_u64)mc->gregs[REG_EFL];
    memset(h->xmm, 0, sizeof h->xmm);
}
#define HOST_FAULT_ERR(uc) ((unsigned long)(uc)->uc_mcontext.gregs[REG_ERR])
static void hostctx_set_exit(ucontext_t *uc, const a64_hostctx *h) {
    mcontext_t *mc = &uc->uc_mcontext;
    mc->gregs[REG_RSP] = (greg_t)h->gpr[4]; mc->gregs[REG_RAX] = (greg_t)h->gpr[0]; mc->gregs[REG_RIP] = (greg_t)h->rip;
}
#define HOST_FAULT_RSP(uc) ((a64_u64)(uc)->uc_mcontext.gregs[REG_RSP])
#endif

static void on_fault(int sig, siginfo_t *si, void *ud) {
    ucontext_t *uc = ud;
    a64_u64 addr = si && si->si_addr ? (a64_u64)(uintptr_t)si->si_addr : 0;
#ifdef A64_HAVE_JIT
    unsigned long err = HOST_FAULT_ERR(uc);
    if ((sig == SIGSEGV || sig == SIGBUS) && (err & 2) && a64_jit_write_fault(addr)) return;
#endif
    if (!g_in_guest) {
        struct sigaction sa;
        memset(&sa, 0, sizeof sa);
        sa.sa_handler = SIG_DFL;
        sigaction(sig, &sa, NULL);
        raise(sig);
        return;
    }
#ifdef A64_HAVE_JIT
    if (g_cpu) {
        a64_hostctx h;
        memset(&h, 0, sizeof h);
        hostctx_from(&h, uc);
        a64_jit_recover(g_cpu, &h);
        if (g_unwind_mode) {
            static int n;
            a64_u64 frsp = HOST_FAULT_RSP(uc);
            if (a64_jit_unwind(g_cpu, &h, A64_EXIT_STOP)) {
                /* o g_exit lê o quadro em h.gpr[4]: só vale acima (ou no) rsp da falta, senão é pilha já reusada */
                if (h.gpr[4] < frsp) {
                    static const char m[] = "a64host: a64_jit_unwind para baixo do rsp da falta (quadro do g_exit já reusado)\n";
                    write(2, m, sizeof m - 1);
                    _exit(6);
                }
                if (++n > 1000) { static const char m[] = "a64host: desenrolar em laço\n"; write(2, m, sizeof m - 1); _exit(5); }
                volatile a64_u8 *z = (volatile a64_u8 *)(uintptr_t)(frsp - 128);
                for (int i = 0; i < 128; i++) z[i] = 0x5A;
                hostctx_set_exit(uc, &h);
                g_fault_sig = sig;
                g_fault_addr = addr;
                g_unwound = 1;
                g_in_guest = 0;
                return;
            }
        }
        a64_jit_abort(g_cpu);
    }
#else
    (void)uc;
#endif
    g_fault_sig = sig;
    g_fault_addr = addr;
    g_faulted = 1;
    g_in_guest = 0;
    siglongjmp(g_jb, 1);
}

static int map_span(a64_u64 va, a64_u64 len) {
    a64_u64 lo = va & ~0xFFFFull, hi = (va + len + 0xFFFF) & ~0xFFFFull;
    if (hi <= lo) return 0;
#ifdef MAP_FIXED_NOREPLACE
    void *p = mmap((void *)(uintptr_t)lo, (size_t)(hi - lo), PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (p != MAP_FAILED) return 1;
#else
    /* sem MAP_FIXED_NOREPLACE (macOS): só usa a faixa se ela estiver livre inteira */
    int livre = 1;
    for (a64_u64 a = lo; a < hi; a += 0x1000)
        if (page_prot(a, NULL)) { livre = 0; break; }
    if (livre) {
        void *p = mmap((void *)(uintptr_t)lo, (size_t)(hi - lo), PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
        if (p != MAP_FAILED) return 1;
    }
#endif
    /* já mapeado por um PT_LOAD anterior: confere que cobre o intervalo */
    char perm[8];
    for (a64_u64 a = lo; a < hi; a += 0x10000)
        if (!page_prot(a, perm)) {
            fprintf(stderr, "a64host: mmap %llx falhou (%s)\n", (unsigned long long)lo, strerror(errno));
            return 0;
        }
    return 1;
}

static int load_elf(const char *path, a64_u64 *entry) {
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "a64host: não abriu %s\n", path); return 0; }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (n < 64) { fclose(f); return 0; }
    unsigned char *b = malloc((size_t)n);
    if (!b || fread(b, 1, (size_t)n, f) != (size_t)n) { fclose(f); free(b); return 0; }
    fclose(f);
    if (memcmp(b, "\x7f" "ELF", 4) || b[4] != 2 || *(a64_u16 *)(b + 18) != 183) {
        fprintf(stderr, "a64host: %s não é ELF64 AArch64\n", path); free(b); return 0;
    }
    *entry = *(a64_u64 *)(b + 24);
    a64_u64 phoff = *(a64_u64 *)(b + 32);
    a64_u16 phent = *(a64_u16 *)(b + 54), phnum = *(a64_u16 *)(b + 56);
    for (int i = 0; i < phnum; i++) {
        unsigned char *ph = b + phoff + (a64_u64)i * phent;
        if (*(a64_u32 *)ph != 1) continue;
        a64_u64 off = *(a64_u64 *)(ph + 8), va = *(a64_u64 *)(ph + 16);
        a64_u64 fsz = *(a64_u64 *)(ph + 32), msz = *(a64_u64 *)(ph + 40);
        if (va < FZ_IMG_LO || va + msz > FZ_STACK_VA + FZ_STACK_SZ) {
            fprintf(stderr, "a64host: PT_LOAD em %llx fora da faixa dos testes\n", (unsigned long long)va);
            free(b); return 0;
        }
        if (!map_span(va, msz)) { free(b); return 0; }
        memcpy((void *)(uintptr_t)va, b + off, (size_t)fsz);
        if (msz > fsz) memset((void *)(uintptr_t)(va + fsz), 0, (size_t)(msz - fsz));
    }
    free(b);
    return 1;
}

static int handle_svc(a64_cpu *c, int *done) {
    if (c->exit_info == FZ_SVC_DUMP) { dump(c); return 0; }
    if (c->exit_info == FZ_SVC_EXIT0) { *done = 1; fflush(stdout); return 0; }
    switch (c->x[16]) {
    case 1: *done = 1; fflush(stdout); return (int)c->x[0];
    case 4: {
        fflush(stdout);
        const void *buf = (const void *)(uintptr_t)c->x[1];
        size_t len = (size_t)c->x[2];
        int fd = c->x[0] == 2 ? 2 : 1;
        ssize_t w = write(fd, buf, len);
        c->x[0] = w < 0 ? 0 : (a64_u64)w;
        c->nzcv &= ~A64_C;
        return 0;
    }
    case 20: c->x[0] = 1; c->nzcv &= ~A64_C; return 0;
    case 0x4000: dump(c); return 0;
    default:
        fflush(stdout);
        fprintf(stderr, "a64host: syscall %llu não suportada (pc=%llx)\n",
                (unsigned long long)c->x[16], (unsigned long long)c->pc);
        c->x[0] = 78; c->nzcv |= A64_C;
        return 0;
    }
}

static a64_u64 nsec_now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (a64_u64)ts.tv_sec * 1000000000ull + (a64_u64)ts.tv_nsec;
}

static void st_to_cpu(a64_cpu *c, const fz_state *s) {
    memset(c, 0, sizeof *c);
    memcpy(c->x, s->x, sizeof s->x);
    c->x[31] = s->sp;
    c->nzcv = s->nzcv & 0xF0000000u;
    c->fpcr = s->fpcr; c->fpsr = s->fpsr;
    c->pstate = s->pstate & (A64_PS_DIT | A64_PS_SSBS);
    c->tpidr_el0 = s->tpidr;
    memcpy(c->v, s->v, sizeof s->v);
}
static void cpu_to_st(fz_state *s, const a64_cpu *c) {
    memset(s, 0, sizeof *s);
    memcpy(s->x, c->x, sizeof s->x);
    s->sp = c->x[31];
    s->nzcv = c->nzcv; s->fpcr = c->fpcr; s->fpsr = c->fpsr;
    s->pstate = c->pstate & (A64_PS_DIT | A64_PS_SSBS);
    s->tpidr = c->tpidr_el0;
    memcpy(s->v, c->v, sizeof s->v);
}

static int fuzz_main(int engine, a64_u64 budget, const char *inpath, const char *outpath) {
    FILE *f = fopen(inpath, "rb");
    if (!f) { fprintf(stderr, "a64host: não abriu %s\n", inpath); return 2; }
    fz_batch_hdr hdr;
    if (fread(&hdr, sizeof hdr, 1, f) != 1 || hdr.magic != FZ_BATCH_MAGIC ||
        hdr.case_size != sizeof(fz_case) || hdr.res_size != sizeof(fz_result)) {
        fprintf(stderr, "a64host: lote inválido\n"); return 2;
    }
    fz_case *cases = calloc(hdr.ncases ? hdr.ncases : 1, sizeof(fz_case));
    fz_result *res = calloc(hdr.ncases ? hdr.ncases : 1, sizeof(fz_result));
    if (!cases || !res || fread(cases, sizeof(fz_case), hdr.ncases, f) != hdr.ncases) {
        fprintf(stderr, "a64host: lote truncado\n"); return 2;
    }
    fclose(f);
    if (!budget) budget = hdr.budget ? hdr.budget : 100000;
    if (!map_span(FZ_CODE_VA, FZ_CODE_SZ) || !map_span(FZ_SCR_VA, FZ_SCR_SZ)) return 2;
    /* como no a64test e no monitor do oráculo: só os 16 KiB do rascunho existem; o resto do bloco
     * de 64 KiB fica sem acesso (acesso ali é FAULT nos três motores) */
    if (mprotect((void *)(uintptr_t)(FZ_SCR_VA + FZ_SCR_SZ), (size_t)(0x10000 - FZ_SCR_SZ), PROT_NONE) != 0) return 2;
    size_t csz = (sizeof(a64_cpu) + 63u) & ~(size_t)63u;
    a64_cpu *c = aligned_alloc(64, csz);
    if (!c) return 2;
    memset(c, 0, sizeof *c);
    g_cpu = c;
    volatile a64_u32 *code = (volatile a64_u32 *)(uintptr_t)FZ_CODE_VA;
    for (unsigned i = 0; i < FZ_CODE_SZ / 4; i++) code[i] = FZ_TRAP_INSN;
    for (uint32_t ci = 0; ci < hdr.ncases; ci++) {
        fz_case *k = &cases[ci];
        fz_result *r = &res[ci];
        unsigned n = k->ninsn > FZ_MAXINSN ? FZ_MAXINSN : k->ninsn;
        volatile a64_u32 *at = code + FZ_CASE_OFF / 4;
        for (unsigned i = 0; i < n; i++) at[i] = k->insn[i];
        at[n] = FZ_END_INSN;
        a64_invalidate(FZ_CODE_VA + FZ_CASE_OFF, 4ull * (n + 1));
        fz_fill((volatile uint64_t *)(uintptr_t)FZ_SCR_VA, k->scr_seed);
        a64_xmon_release(c);              /* cada caso é uma thread nova, como no runtime (thread_exit) */
        st_to_cpu(c, &k->st);
        c->pc = FZ_CODE_VA + FZ_CASE_OFF;
        int rr;
        g_faulted = 0;
        g_fault_addr = 0;
        if (sigsetjmp(g_jb, 1) != 0) {
            a64_xmon_invalidate(c);       /* a exceção derruba a reserva e o store em curso (userland/a64rt/sig.c) */
            rr = A64_EXIT_FAULT;
            c->exit_info = g_fault_addr;
            c->exit_insn = 0;
        } else {
            g_in_guest = 1;
            if (engine == A64_ENGINE_JIT) {
                for (;;) {
                    rr = a64_run(c, engine);
                    if (rr == A64_EXIT_ICACHE) { a64_invalidate(c->exit_info & ~63ull, 64); continue; }
                    if (rr == A64_EXIT_YIELD) continue;
                    break;
                }
            } else rr = a64_interp_run(c, budget);
            g_in_guest = 0;
        }
        memset(r, 0, sizeof *r);
        r->pc = c->pc;
        r->insn = c->exit_insn;
        switch (rr) {
        case A64_EXIT_SVC:
            r->info = c->exit_info & 0xFFFF;
            r->kind = (r->info == FZ_SVC_DUMP && c->pc == FZ_CODE_VA + FZ_CASE_OFF + 4 * n + 4) ? FZK_END : FZK_SVC;
            break;
        case A64_EXIT_BRK: r->kind = FZK_BRK; r->info = c->exit_info & 0xFFFF; break;
        case A64_EXIT_UDF: r->kind = FZK_UDF; break;
        case A64_EXIT_HLT: r->kind = FZK_HLT; r->info = c->exit_info & 0xFFFF; break;
        case A64_EXIT_FAULT:
            r->kind = FZK_FAULT; r->info = c->exit_info;
            if (g_fault_sig && g_fault_sig != SIGSEGV && g_fault_sig != SIGBUS) {
                r->kind = FZK_OTHER; r->info = 0x8000000000000000ull | (unsigned)g_fault_sig;
            }
            if (r->kind == FZK_FAULT && !r->insn) {
                a64_u64 p = c->pc;
                if (p >= FZ_CODE_VA && p < FZ_CODE_VA + FZ_CODE_SZ) r->insn = *(a64_u32 *)(uintptr_t)p;
            }
            break;
        case A64_EXIT_STOP: r->kind = FZK_BUDGET; break;
        default: r->kind = FZK_OTHER; r->info = (a64_u64)rr; break;
        }
        cpu_to_st(&r->st, c);
        r->scr_hash = fz_hash((const volatile uint8_t *)(uintptr_t)FZ_SCR_VA, FZ_SCR_SZ);
        for (unsigned i = 0; i <= n; i++) at[i] = FZ_TRAP_INSN;
        a64_invalidate(FZ_CODE_VA + FZ_CASE_OFF, 4ull * (n + 1));
    }
    FILE *o = fopen(outpath, "wb");
    if (!o) { fprintf(stderr, "a64host: não criou %s\n", outpath); return 2; }
    if (fwrite(res, sizeof(fz_result), hdr.ncases, o) != hdr.ncases) { fclose(o); return 2; }
    fclose(o);
    return 0;
}

static int host_main(int argc, char **argv) {
    int engine = A64_ENGINE_INTERP, ai = 1;
    a64_u64 budget = 0;
    const char *argv0 = NULL, *fuzz_in = NULL, *fuzz_out = NULL;
    for (; ai < argc && argv[ai][0] == '-'; ai++) {
        if (!strcmp(argv[ai], "--jit")) engine = A64_ENGINE_JIT;
        else if (!strcmp(argv[ai], "--trace")) g_trace = 1;
        else if (!strcmp(argv[ai], "--count")) g_count = 1;
        else if (!strcmp(argv[ai], "--tempo")) g_tempo = 1;
        else if (!strcmp(argv[ai], "--budget") && ai + 1 < argc) budget = strtoull(argv[++ai], NULL, 0);
        else if (!strcmp(argv[ai], "--argv0") && ai + 1 < argc) argv0 = argv[++ai];
        else if (!strcmp(argv[ai], "--fuzz") && ai + 2 < argc) { fuzz_in = argv[++ai]; fuzz_out = argv[++ai]; }
        else { fprintf(stderr, "a64host: opção desconhecida %s\n", argv[ai]); return 2; }
    }
    { const char *u = getenv("A64HOST_UNWIND"); g_unwind_mode = u && *u == '1'; }
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_fault;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL);
    sigaction(SIGILL, &sa, NULL);
    if (fuzz_in) return fuzz_main(engine, budget, fuzz_in, fuzz_out);
    if (ai >= argc) {
        fprintf(stderr, "uso: a64host [--jit] [--count] [--tempo] [--budget N] [--argv0 NOME] programa.elf [args]\n"
                        "     a64host [--jit] [--budget N] --fuzz lote.bin saida.bin\n");
        return 2;
    }

    a64_u64 entry;
    if (!load_elf(argv[ai], &entry)) return 2;
    if (!map_span(FZ_STACK_VA, FZ_STACK_SZ)) return 2;

    int gargc = argc - ai;
    const char **gv = calloc((size_t)gargc + 1, sizeof(char *));
    for (int i = 0; i < gargc; i++) gv[i] = argv[ai + i];
    if (argv0) gv[0] = argv0;
    a64_u64 gargv;
    a64_u64 sp = fz_stack_layout(FZ_STACK_VA, gargc, gv, &gargv);

    size_t csz = (sizeof(a64_cpu) + 63u) & ~(size_t)63u;
    a64_cpu *c = aligned_alloc(64, csz);
    if (!c) return 2;
    memset(c, 0, sizeof *c);
    c->pc = entry;
    c->x[31] = sp;
    c->x[0] = (a64_u64)gargc;
    c->x[1] = gargv;
    c->x[30] = 0;
    g_cpu = c;

    int done = 0, status = 0;
    a64_u64 steps = 0, acc_ns = 0;
    if (sigsetjmp(g_jb, 1) != 0) {
        fflush(stdout);
        int sig = g_fault_sig;
        if (sig != SIGSEGV && sig != SIGBUS) {
            fprintf(stderr, "HOSTEXC %d pc=%016llx\n", sig, (unsigned long long)c->pc);
            dump(c);
            return 140;
        }
        fprintf(stderr, "FAULT pc=%016llx addr=%016llx\n", (unsigned long long)c->pc, (unsigned long long)g_fault_addr);
        dump(c);
        return 139;
    }
    while (!done) {
        int r;
        g_in_guest = 1;
        if (g_count || g_trace || budget) {
            if (g_trace) fprintf(stderr, "%016llx: %08x\n", (unsigned long long)c->pc, *(a64_u32 *)(uintptr_t)c->pc);
            r = a64_interp_step(c);
            g_in_guest = 0;
            if (r <= A64_BRANCH) {
                steps++;
                if (budget && steps >= budget) {
                    fprintf(stderr, "a64host: orçamento esgotado\n");
                    dump(c);
                    return 3;
                }
                continue;
            }
            if (r == A64_EXIT_ICACHE) { a64_invalidate(c->exit_info & ~63ull, 64); continue; }
            if (r == A64_EXIT_YIELD) continue;
            steps++;
        } else {
            a64_u64 t0 = nsec_now();
            r = a64_run(c, engine);
            acc_ns += nsec_now() - t0;
            g_in_guest = 0;
            if (g_unwound) siglongjmp(g_jb, 1);    /* A64HOST_UNWIND: a falta é relatada como no longjmp */
        }
        if (r != A64_EXIT_SVC) fflush(stdout);
        switch (r) {
        case A64_EXIT_SVC: status = handle_svc(c, &done); break;
        case A64_EXIT_BRK:
            fprintf(stderr, "BRK #%llx pc=%016llx\n", (unsigned long long)c->exit_info, (unsigned long long)c->pc);
            dump(c); return 133;
        case A64_EXIT_UDF:
            fprintf(stderr, "UDF %08x pc=%016llx\n", c->exit_insn, (unsigned long long)c->pc);
            dump(c); return 132;
        case A64_EXIT_HLT:
            fprintf(stderr, "HLT pc=%016llx\n", (unsigned long long)c->pc); return 132;
        case A64_EXIT_FAULT:
            fprintf(stderr, "FAULT pc=%016llx addr=%016llx\n", (unsigned long long)c->pc, (unsigned long long)c->exit_info);
            dump(c); return 139;
        case A64_EXIT_STOP: break;
        case A64_EXIT_ICACHE: a64_invalidate(c->exit_info & ~63ull, 64); break;
        case A64_EXIT_YIELD: break;
        default:
            fprintf(stderr, "a64host: saída %d inesperada\n", r); return 4;
        }
    }
    if (g_count) fprintf(stderr, "insns %llu\n", (unsigned long long)steps);
    if (g_tempo) fprintf(stderr, "tempo_ns %llu\n", (unsigned long long)acc_ns);
    return status;
}

#ifdef __APPLE__
/* No Rosetta 2 a pilha da thread principal fica em algum ponto de [0x300000000, 0x310000000), com 56 MiB de guarda
 * logo abaixo: a menos de 1 GiB do rascunho dos lotes (FZ_SCR_VA), ao alcance de um load/store com registrador de
 * deslocamento (UXTW/SXTW de 32 bits aleatórios). Na guarda o processo morre sem SIGSEGV (o XNU, e o Rosetta mesmo
 * depois de a guarda virar um mapeamento PROT_NONE comum); na pilha o store dava certo e corrompia o harness. Com o
 * ASLR, a saída 139 aparecia em ~30% das rodadas do simd.ls_regoff e o mesmo endereço podia falhar num processo
 * (interpretador) e não no outro (JIT). Aqui o trabalho roda numa thread com pilha longe (0x5000_0000_0000) e a
 * janela inteira vira memória anônima zerada e gravável, igual nos dois processos: um acesso ali não falha (no QEMU
 * falharia; o a64fuzz_host só compara interpretador × JIT). Sobram os 128 KiB do topo da pilha principal, que ela
 * usa para pthread_join/exit. */
#include <pthread.h>
typedef struct { int argc; char **argv; int rc; } host_args;
static void *host_thread(void *p) { host_args *a = p; a->rc = host_main(a->argc, a->argv); return NULL; }
/* [lo, hi) vira anônimo zerado: os buracos livres e, das regiões que já existem, só a guarda (sem acesso) e a parte
 * da pilha principal abaixo de 'vivo' (o topo [vivo, topo) continua sendo a pilha da thread principal) */
static void janela_zerada(uintptr_t lo, uintptr_t hi, uintptr_t vivo, uintptr_t topo) {
    for (uintptr_t a = lo; a < hi;) {
        mach_vm_address_t r = a;
        mach_vm_size_t rsz = 0;
        vm_region_basic_info_data_64_t inf;
        mach_msg_type_number_t n = VM_REGION_BASIC_INFO_COUNT_64;
        mach_port_t o = MACH_PORT_NULL;
        uintptr_t fim, ate;
        int ok = mach_vm_region(mach_task_self(), &r, &rsz, VM_REGION_BASIC_INFO_64, (vm_region_info_t)&inf, &n, &o) == KERN_SUCCESS;
        if (!ok || r >= hi) fim = ate = hi;                       /* livre até o fim da janela */
        else if (r > a) fim = ate = (uintptr_t)r;                 /* livre até a próxima região */
        else {
            fim = (uintptr_t)(r + rsz) < hi ? (uintptr_t)(r + rsz) : hi;
            int pilha = vivo >= a && vivo < (uintptr_t)(r + rsz) && topo <= (uintptr_t)(r + rsz);
            ate = inf.protection == VM_PROT_NONE ? fim : pilha ? vivo : a;
        }
        if (ate > a) mmap((void *)a, ate - a, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
        a = fim;
    }
}
int main(int argc, char **argv) {
    const size_t pilha = 64u << 20;
    void *base = mmap((void *)(uintptr_t)0x500000000000ull, pilha, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (base == MAP_FAILED || (uintptr_t)base < 0x100000000000ull) return host_main(argc, argv);
    uintptr_t topo = (uintptr_t)pthread_get_stackaddr_np(pthread_self());
    uintptr_t vivo = ((uintptr_t)&base - (128u << 10)) & ~(uintptr_t)0xFFF;
    if (topo > 0x300000000ull && topo <= 0x310000000ull) janela_zerada(0x300000000ull, 0x310000000ull, vivo, topo);
    pthread_attr_t at;
    pthread_attr_init(&at);
    pthread_attr_setstack(&at, base, pilha);
    host_args a = { argc, argv, 2 };
    pthread_t t;
    if (pthread_create(&t, &at, host_thread, &a)) return 2;
    pthread_join(t, NULL);
    exit(a.rc);
}
#else
int main(int argc, char **argv) { return host_main(argc, argv); }
#endif
