/* mOS — GDT, TSS, IDT, PIC 8259, PIT 8254 e tratamento de exceções */
#include "kernel.h"
#include "proc.h"              /* FPU_AREA (fpu_init) */

/* ------------------------------------------------------------------ GDT */
typedef struct PACKED { u16 limit; u64 base; } dtr_t;
typedef struct PACKED {
    u32 rsv0; u64 rsp[3]; u64 rsv1; u64 ist[7]; u64 rsv2; u16 rsv3; u16 iopb;
} tss_t;

/* 0x00..0x20: nulo, código/dados do kernel e do usuário; a partir de 0x28, um TSS (16 bytes) por núcleo */
static u64 gdt[5 + 2 * MAX_CPUS] ALIGNED(16);
static tss_t tss[MAX_CPUS] ALIGNED(16);
static u8 ist_stack[16384] ALIGNED(16);
extern void gdt_load(dtr_t *d, u16 tss_sel);
extern void idt_load(dtr_t *d);

static void tss_desc(int cpu, u64 ist_top) {
    tss_t *t = &tss[cpu];
    memset(t, 0, sizeof *t);
    t->ist[0] = ist_top;
    t->iopb = sizeof *t;
    u64 base = (u64)t, lim = sizeof *t - 1;
    gdt[5 + 2 * cpu] = (lim & 0xFFFF) | ((base & 0xFFFFFF) << 16) | (0x89ULL << 40) | (((lim >> 16) & 0xF) << 48) | (((base >> 24) & 0xFF) << 56);
    gdt[6 + 2 * cpu] = base >> 32;
}

void gdt_init(void) {
    gdt[0] = 0;
    gdt[1] = 0x00AF9A000000FFFFULL; /* 0x08 código kernel 64 bits */
    gdt[2] = 0x00CF92000000FFFFULL; /* 0x10 dados kernel */
    gdt[3] = 0x00AFFA000000FFFFULL; /* 0x18 código usuário */
    gdt[4] = 0x00CFF2000000FFFFULL; /* 0x20 dados usuário */
    tss_desc(0, (u64)ist_stack + sizeof(ist_stack));
    static dtr_t d;
    d.limit = sizeof(gdt) - 1;
    d.base = (u64)gdt;
    gdt_load(&d, 0x28);
}

/* AP: o próprio TSS (rsp0 das threads que ele roda; pilha IST para NMI e falta dupla) */
void cpu_tss_init(int cpu, u64 ist_top) {
    if (cpu <= 0 || cpu >= MAX_CPUS) return;
    tss_desc(cpu, ist_top);
    u16 sel = (u16)(0x28 + 16 * cpu);
    __asm__ volatile("ltr %0" :: "r"(sel));
}

/* ------------------------------------------------------------------ IDT */
typedef struct PACKED { u16 off0, sel; u8 ist, type; u16 off1; u32 off2, zero; } idt_gate_t;
static idt_gate_t idt[256] ALIGNED(16);
extern u64 isr_table[];
static irq_handler_t irq_handlers[17];

static const char *exc_names[32] = {
    "Divisão por zero", "Debug", "NMI", "Breakpoint", "Overflow", "Bound", "Opcode inválido",
    "Dispositivo indisponível", "Falta dupla", "Coprocessador", "TSS inválido", "Segmento ausente",
    "Falha de pilha", "Proteção geral", "Falta de página", "Reservado", "Erro x87", "Alinhamento",
    "Machine check", "Erro SIMD", "Virtualização", "Controle", "Res", "Res", "Res", "Res", "Res",
    "Res", "Hypervisor", "VMM", "Segurança", "Res"
};

static void set_gate(int n, u64 h, u8 ist) {
    idt[n].off0 = h & 0xFFFF;
    idt[n].sel = 0x08;
    idt[n].ist = ist;
    idt[n].type = 0x8E;
    idt[n].off1 = (h >> 16) & 0xFFFF;
    idt[n].off2 = h >> 32;
    idt[n].zero = 0;
}

extern void isr128(void), isr224(void), isr240(void), isr242(void), isr255(void), isr_wake(void);

void tss_set_rsp0(u64 rsp0) { tss[this_cpu()].rsp[0] = rsp0; }

void idt_init(void) {
    for (int i = 0; i < 49; i++) set_gate(i, isr_table[i], (i == 8 || i == 2) ? 1 : 0);
    set_gate(0x80, (u64)isr128, 0);
    idt[0x80].type = 0xEE;          /* DPL 3: o ring 3 pode chamar int 0x80 */
    set_gate(0xE0, (u64)isr224, 0);    /* MSI/MSI-X (dev/nvme.c) */
    set_gate(0xF0, (u64)isr240, 0);
    set_gate(0xF1, (u64)isr_wake, 0);  /* acorda os APs de par_for (arch/smp.c) */
    set_gate(0xF2, (u64)isr242, 0);    /* "olhe o escalonador": TLB e threads mortas em outro núcleo (proc/sched.c) */
    set_gate(0xFF, (u64)isr255, 0);
    static dtr_t d;
    d.limit = sizeof(idt) - 1;
    d.base = (u64)idt;
    idt_load(&d);
}

void irq_install(int irq, irq_handler_t h) {
    if (irq >= 0 && irq < 17) irq_handlers[irq] = h;
    if (irq < 16) pic_unmask(irq);
}

extern void panic_screen(const char *msg, int_frame_t *f);
volatile u32 g_irqoff[MAX_CPUS];
extern bool app_guard_fault(int_frame_t *f);
extern bool app_guard_watchdog(int_frame_t *f);
extern bool app_guard_nmi(int_frame_t *f, bool nested);
extern void app_guard_ap_tick(void);
/* proc/: troca de contexto, syscalls e falhas de processos (fracos = kernel sem processos) */
__attribute__((weak)) u64 sched_irq_exit(int_frame_t *f, bool timer) { (void)timer; return (u64)f; }
__attribute__((weak)) u64 proc_syscall(int_frame_t *f) { f->rax = (u64)-1; return (u64)f; }
__attribute__((weak)) u64 proc_fault(int_frame_t *f, u64 cr2) { (void)cr2; return (u64)f; }
__attribute__((weak)) void lapic_eoi(void) {}
/* trava grande do kernel e estado por núcleo (proc/sched.c); fracos = um núcleo, sem trava */
__attribute__((weak)) bool sched_nested(void) { return false; }
__attribute__((weak)) void sched_kentry(int_frame_t *f) { (void)f; }
__attribute__((weak)) void sched_klock(void) {}
__attribute__((weak)) bool sched_ktry(void) { return true; }
__attribute__((weak)) u64 sched_dead_check(int_frame_t *f) { (void)f; return 0; }
__attribute__((weak)) u64 sched_kexit(u64 r) { return r; }
__attribute__((weak)) u64 proc_syscall_fast(int_frame_t *f) { (void)f; return 0; }
__attribute__((weak)) u64 sched_irq_exit_nobkl(int_frame_t *f) { return (u64)f; }
__attribute__((weak)) bool sched_kstack_guard_hit(u64 addr) { (void)addr; return false; }
__attribute__((weak)) void sched_post(void) {}

static void exc_panic(int_frame_t *f) {
    char msg[160];
    u64 cr2;
    __asm__ volatile("mov %%cr2,%0" : "=r"(cr2));
    snprintf(msg, sizeof(msg), "%s (vetor %llu, erro 0x%llx) em RIP=0x%llx CR2=0x%llx [núcleo %d]",
             exc_names[f->vector], f->vector, f->error, f->rip, cr2, this_cpu());
    kprintf("\n*** EXCEÇÃO: %s\n", msg);
    extern bool sched_kstack_guard_hit(u64 addr);
    bool guard = (f->cs & 3) != 3 && (sched_kstack_guard_hit(cr2) || sched_kstack_guard_hit(f->rsp));
    if (!guard) {   /* para traduzir em funções (build com /map): base de carga, registradores e endereços do kernel na pilha */
        extern char __ImageBase;
        u64 kb = (u64)&__ImageBase;
        kprintf("*** kernel em 0x%llx (RIP-base = 0x%llx) rax=%llx rbx=%llx rcx=%llx rdx=%llx rsi=%llx rdi=%llx\n",
                kb, f->rip - kb, f->rax, f->rbx, f->rcx, f->rdx, f->rsi, f->rdi);
        const u64 *sp = (const u64 *)(f->rsp & ~7ULL);
        if (f->vector == 13 && (f->rsp & 63) == 0)   /* XRSTOR com #GP: o cabeçalho XSAVE (rsp+512..575) e o MXCSR */
            kprintf("*** XSAVE em rsp: XSTATE_BV %llx XCOMP_BV %llx [528] %llx [536] %llx MXCSR %x máscara %x\n",
                    sp[64], sp[65], sp[66], sp[67], ((const u32 *)sp)[6], ((const u32 *)sp)[7]);
        int shown = 0;
        for (int i = 0; i < 512 && shown < 16; i++) {
            u64 v = sp[i];
            if (kb && v > kb && v < kb + 0x1000000ULL) { kprintf("***   [rsp+%d] base+0x%llx\n", i * 8, v - kb); shown++; }
        }
    }
    panic_screen(msg, f);
    extern void bootlog_panic(void);
    bootlog_panic();                    /* \EFI\mOS\boot.log no PC (fs/bootlog.c), depois da tela */
    for (;;) { cli(); hlt(); }
}

/* ---- falha do kernel a serviço de um processo: só ele morre (item 8 de docs/nucleo-plano.md)
 *
 * Uma exceção de CPL 0 dentro de uma syscall (ou do tratamento de uma falta vinda do ring 3) era sempre tela de pânico,
 * mesmo quando o erro só atinge o processo que chamou (um ponteiro do usuário mal conferido, um caso não previsto
 * numa syscall pouco usada). Agora, quando é seguro desfazer a pilha, a syscall é abandonada e o processo encerrado
 * com SIGKILL; o resto do sistema segue. Mesmas regras do ui/appguard.c, por thread:
 *  - a guarda é da thread atual (uma syscall que liga as interrupções pode ser preemptada e voltar em outro núcleo)
 *    e a falta caiu na pilha do kernel dela, acima do ponto da guarda;
 *  - nenhuma seção irq_save aberta além das que já estavam na entrada (todo spinlock passa por irq_save), e a trava
 *    grande com este núcleo;
 *  - fora de um par_for postado por este núcleo e longe da página de guarda da pilha (estouro continua em pânico);
 *  - só #DE, #BR, #UD, #NM, #GP, #PF, #MF, #AC e #XM.
 * O XNU entra em pânico nesses casos. Aqui a troca é a mesma do appguard: o que a syscall alocou ou deixou pela metade
 * nas estruturas do processo morre com ele; uma estrutura global no meio de uma alteração continua um risco. */
typedef struct { _Alignas(16) u8 b[256]; } kjmp_buf_t;
__attribute__((returns_twice)) int kjmp_set(kjmp_buf_t *b);
__attribute__((noreturn)) void kjmp_go(kjmp_buf_t *b, int v);
extern bool bkl_held(void);
typedef struct {
    kjmp_buf_t jb;
    thread_t *th;              /* dona da guarda (NULL = livre) */
    u64 rsp;                   /* rsp do quadro guardado: a falta tem de estar abaixo dele, na mesma pilha */
    u64 nr;                    /* número da syscall (ou ~vetor da falta do ring 3) */
    u32 irqoff;                /* g_irqoff na entrada */
    u8 vec;
    u64 rip, cr2;
} sysguard_t;
static sysguard_t sysg[MAX_CPUS];

static __attribute__((noinline, noreturn)) void sysguard_trampoline(void) {
    kjmp_go(&sysg[this_cpu()].jb, 1);
}

/* exceção de CPL 0: true = o frame agora volta à guarda da syscall */
static bool sysguard_fault(int_frame_t *f) {
    int me = this_cpu();
    sysguard_t *g = &sysg[me];
    thread_t *t = thread_current();
    if (!t || !t->proc || g->th != t || (f->cs & 3)) return false;
    switch (f->vector) {
    case 0: case 5: case 6: case 7: case 13: case 14: case 16: case 17: case 19: break;
    default: return false;
    }
    u64 lo = (u64)t->kstack, hi = t->kstack_top;
    if (!lo || f->rsp > g->rsp || f->rsp < lo + 4096 + 2048 || f->rsp >= hi) return false;
    extern bool par_busy_here(void);
    if (g_irqoff[me] != g->irqoff || !bkl_held() || par_busy_here()) return false;
    u64 cr2;
    __asm__ volatile("mov %%cr2,%0" : "=r"(cr2));
    if (sched_kstack_guard_hit(cr2) || sched_kstack_guard_hit(f->rsp)) return false;
    g->vec = (u8)f->vector; g->rip = f->rip; g->cr2 = cr2;
    f->rsp = ((f->rsp - 512) & ~15ULL) - 8;      /* o trampolim roda abaixo do ponto da falha, como numa chamada */
    f->rip = (u64)sysguard_trampoline;
    return true;
}

#if defined(MOS_UNIT_TESTS) || defined(MOS_TESTE_FALHA_KERNEL)
/* userland/kfalhateste.c: provoca a falha do kernel dentro da syscall (só nos kernels de teste) */
#define SYS_TESTE_FALHA 0x6B66616CULL
static __attribute__((noinline)) void teste_falha(int_frame_t *f) {   /* noinline: a falta cai um quadro abaixo */
    if (f->rax == SYS_TESTE_FALHA) { volatile u64 *nc = (volatile u64 *)0x8000000000000000ULL; *nc = 1; }   /* #GP */
    if (f->rax == SYS_TESTE_FALHA + 1) __asm__ volatile("ud2");                                            /* #UD */
}
#else
static inline void teste_falha(int_frame_t *f) { (void)f; }
#endif

/* roda fn (proc_syscall ou proc_fault) com a guarda; se o kernel falhar dentro dela, encerra o processo */
static u64 sysguard_run(int_frame_t *f, u64 nr, u64 cr2, bool sys) {
    int me = this_cpu();
    sysguard_t *g = &sysg[me];
    thread_t *t = thread_current();
    if (!t || !t->proc || g->th) return sys ? proc_syscall(f) : proc_fault(f, cr2);   /* sem guarda: como antes */
    g->th = t;
    g->nr = nr;
    g->irqoff = g_irqoff[me];
    if (kjmp_set(&g->jb)) {
        /* voltou do trampolim: a syscall foi abandonada no meio. g é o deste núcleo (o trampolim usou this_cpu) */
        cli();
        me = this_cpu();
        g = &sysg[me];
        g->th = NULL;
        extern char __ImageBase;
        u64 kb = (u64)&__ImageBase;
        process_t *p = t->proc;
        kprintf("\n*** kernel: %s (vetor %u) em RIP=base+0x%llx CR2=0x%llx %s 0x%llx de %s (pid %d), thread %d: "
                "o processo é encerrado, o sistema segue [núcleo %d]\n",
                exc_names[g->vec], g->vec, g->rip - kb, g->cr2, sys ? "na syscall" : "na falta do ring 3, vetor",
                sys ? g->nr : ~g->nr, p->name, p->pid, t->id, me);
        if (!proc_kill(p->pid)) exc_panic(f);
        u64 r = sched_dead_check(f);
        return r ? r : (u64)f;
    }
    g->rsp = (u64)__builtin_frame_address(0);
    if (sys) teste_falha(f);
    u64 r = sys ? proc_syscall(f) : proc_fault(f, cr2);
    /* a syscall pode ter ligado as interrupções, saído da CPU e voltado em outro núcleo: solta a guarda de onde ela está */
    sysguard_t *h = &sysg[this_cpu()];
    if (h->th == t) h->th = NULL;
    if (g != h && g->th == t) g->th = NULL;
    return r;
}

/* IRQs do PIC (PIT, PS/2; só chegam ao BSP): rodam sem a trava grande — só mexem nos próprios buffers */
static void (*msi_handlers[4])(void);
static int nmsi;
static void msi_register(void (*fn)(void)) {
    if (!fn) return;
    for (int i = 0; i < nmsi; i++) if (msi_handlers[i] == fn) return;
    if (nmsi < 4) msi_handlers[nmsi++] = fn;
}
void msi_set_handler(void (*fn)(void)) { msi_register(fn); }
void msi_add_handler(void (*fn)(void)) { msi_register(fn); }
static void msi_dispatch(void) {
    for (int i = 0; i < nmsi; i++) msi_handlers[i]();
    lapic_eoi();
}

static int pic_irq(int_frame_t *f) {
    int irq = (int)f->vector - 32;
    if (irq >= 0 && irq < 17 && irq_handlers[irq]) irq_handlers[irq](f);
    if (irq >= 8 && irq < 16) outb(0xA0, 0x20);
    if (irq < 16) outb(0x20, 0x20);
    return irq;
}

/* devolve o frame a ser restaurado por isr_common (outro = troca de contexto).
 * 0xF0 = temporizador do LAPIC (fatia nos APs), 0xF2 = IPI de "olhe o escalonador/TLB" (proc/sched.c). */
u64 isr_dispatch(int_frame_t *f) {
    if (sched_nested()) {           /* interrupção no meio da espera pela trava grande: só o mínimo */
        if (f->vector == 2 && app_guard_nmi(f, true)) return (u64)f;   /* NMI do watchdog de apps: agora não */
        if (f->vector < 32) exc_panic(f);
        if (f->vector == 0xE0) { msi_dispatch(); return (u64)f; }
        if (f->vector == 0xF0 || f->vector == 0xF2) { lapic_eoi(); if (f->vector == 0xF0) cpufreq_ap_tick(); }
        else if (f->vector != 0xFF) pic_irq(f);
        return (u64)f;
    }
    sched_kentry(f);
    u64 r;
    if (f->vector == 0x80) {
        r = proc_syscall_fast(f);                /* tempo, pid, uid, CPUs: sem a trava grande (process.c) */
        if (r) return sched_kexit(r);
        sched_klock();
        r = sched_dead_check(f);
        if (!r) r = sysguard_run(f, f->rax, 0, true);
    } else if (f->vector == 0xE0) {
        msi_dispatch();
        r = (u64)f;
    } else if (f->vector == 0xF0 || f->vector == 0xF2) {
        lapic_eoi();
        if (f->vector == 0xF0 && this_cpu()) app_guard_ap_tick();   /* vigia o núcleo 0 (app travado com IF=0) */
        if (f->vector == 0xF0) cpufreq_ap_tick();                   /* P-state e carga deste núcleo (dev/cpufreq.c) */
        if (sched_ktry()) r = sched_irq_exit(f, this_cpu() != 0 || f->vector == 0xF2);
        else r = sched_irq_exit_nobkl(f);                            /* AP com a trava grande ocupada: escalona sem ela */
    } else if (f->vector == 0xFF) {
        r = (u64)f;                                           /* espúria: sem EOI */
    } else if (f->vector < 32) {
        if (f->vector == 2 && app_guard_nmi(f, false)) return sched_kexit((u64)f);   /* NMI do watchdog de apps */
        if ((f->cs & 3) != 3 || f->vector == 8 || f->vector == 2 || f->vector == 18) {
            if ((f->cs & 3) != 3 && sysguard_fault(f)) return sched_kexit((u64)f);    /* syscall caiu: só o processo */
            if ((f->cs & 3) != 3 && app_guard_fault(f)) return sched_kexit((u64)f);   /* app do sistema caiu: só ele (ui/appguard.c) */
            exc_panic(f);
        }
        u64 cr2;
        __asm__ volatile("mov %%cr2,%0" : "=r"(cr2));
        sched_klock();
        r = sched_dead_check(f);
        if (!r) r = sysguard_run(f, ~(u64)f->vector, cr2, false);   /* só o processo morre */
    } else {
        int irq = pic_irq(f);
        if (irq == 0 && app_guard_watchdog(f)) return sched_kexit((u64)f);   /* app do sistema travado: só ele (ui/appguard.c) */
        r = sched_ktry() ? sched_irq_exit(f, irq == 0) : (u64)f;
    }
    return sched_kexit(r);
}

/* ------------------------------------------------------------------ PIC */
static u16 pic_mask = 0xFFFB; /* tudo mascarado exceto a cascata (IRQ2) */

void pic_init(void) {
    outb(0x20, 0x11); io_wait(); outb(0xA0, 0x11); io_wait();
    outb(0x21, 32);   io_wait(); outb(0xA1, 40);   io_wait();
    outb(0x21, 4);    io_wait(); outb(0xA1, 2);    io_wait();
    outb(0x21, 1);    io_wait(); outb(0xA1, 1);    io_wait();
    outb(0x21, pic_mask & 0xFF);
    outb(0xA1, pic_mask >> 8);
}

void pic_unmask(int irq) {
    pic_mask &= ~(1 << irq);
    outb(0x21, pic_mask & 0xFF);
    outb(0xA1, pic_mask >> 8);
}

/* ------------------------------------------------------------------ PIT */
static volatile u64 ticks_ms;
static u32 pit_hz = 1000;

static void pit_irq(int_frame_t *f) { (void)f; ticks_ms += 1000 / pit_hz; }

void pit_init(u32 hz) {
    pit_hz = hz;
    u32 div = 1193182 / hz;
    outb(0x43, 0x36);
    outb(0x40, div & 0xFF);
    outb(0x40, div >> 8);
    irq_install(0, pit_irq);
}

/* O tique do PIT conta interrupções: sob carga (TCG, ou o BSP muito tempo com IF=0 sob a trava grande) as que
 * chegam juntas viram uma só e o relógio atrasa. Por isso o timer_ticks() lê o relógio de arch/clock.c (TSC
 * invariante ou HPET) assim que ele está calibrado; o PIT só acorda o núcleo e serve de relógio antes disso e
 * em máquina sem HPET. */
u64 pit_ticks(void) { return ticks_ms; }
extern u64 clock_ms(void);
u64 timer_ticks(void) { return clock_ms(); }

void sleep_ms(u64 ms) {
    u64 end = timer_ticks() + ms;
    while (timer_ticks() < end) hlt();
}

u64 rdtsc(void) {
    u32 lo, hi;
    __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi));
    return ((u64)hi << 32) | lo;
}

static void cpuid(u32 leaf, u32 *a, u32 *b, u32 *c, u32 *d) {
    __asm__ volatile("cpuid" : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d) : "a"(leaf), "c"(0));
}

void cpu_info(char *vendor, char *brand) {
    u32 r[4];
    cpuid(0, &r[0], &r[1], &r[2], &r[3]);
    memcpy(vendor, &r[1], 4); memcpy(vendor + 4, &r[3], 4); memcpy(vendor + 8, &r[2], 4);
    vendor[12] = 0;
    cpuid(0x80000000, &r[0], &r[1], &r[2], &r[3]);
    if (r[0] >= 0x80000004) {
        for (u32 i = 0; i < 3; i++) {
            cpuid(0x80000002 + i, &r[0], &r[1], &r[2], &r[3]);
            memcpy(brand + i * 16, r, 16);
        }
        brand[48] = 0;
        char *s = brand;
        while (*s == ' ') s++;
        memmove(brand, s, strlen(s) + 1);
    } else {
        strcpy(brand, "Processador x86_64");
    }
}

/* AVX como no macOS. Com XSAVE e AVX na CPU, liga CR4.OSXSAVE e XCR0 = x87 | SSE | AVX, e a troca de contexto
 * (arch/x86.S) passa a salvar o estado com XSAVE na área de FPU_AREA bytes abaixo de cada quadro (os 512 primeiros
 * continuam a imagem FXSAVE). O JavaScriptCore do Claude Code (Bun) decide usar AVX só pelo bit do CPUID, sem olhar o
 * OSXSAVE: com o AVX desligado, o JIT gerava vmovq e dava #UD. Quem confere o XGETBV (Chromium, Skia) passa a usar AVX
 * também, com os registradores YMM salvos na troca. Sem XSAVE ou sem AVX, nada muda (FXSAVE). Roda antes do smp_init:
 * os APs copiam o CR4 e o XCR0 do BSP (arch/smp.c). */
u8 g_use_xsave;
void fpu_init(void) {
    u32 a, b, c, d;
    cpuid(1, &a, &b, &c, &d);
    if (!((c >> 26) & 1) || !((c >> 28) & 1)) { kprintf("fpu: sem XSAVE/AVX na CPU, FXSAVE\n"); return; }
    u64 cr4;
    __asm__ volatile("mov %%cr4, %0" : "=r"(cr4));
    __asm__ volatile("mov %0, %%cr4" :: "r"(cr4 | (1ULL << 18)));                    /* OSXSAVE */
    cpuid(0xD, &a, &b, &c, &d);                                                       /* EAX: bits do XCR0 suportados */
    u32 supported = a;
    u64 xcr0 = 0x7;                                                                   /* x87 | SSE | AVX */
    if ((supported & 7) != 7) {
        __asm__ volatile("mov %0, %%cr4" :: "r"(cr4));
        kprintf("fpu: XCR0 sem AVX (suportados 0x%x), FXSAVE\n", supported);
        return;
    }
    __asm__ volatile("xsetbv" :: "c"(0), "a"((u32)xcr0), "d"((u32)(xcr0 >> 32)));
    u32 lo, hi;
    __asm__ volatile("xgetbv" : "=a"(lo), "=d"(hi) : "c"(0));
    u64 got = (u64)hi << 32 | lo;
    cpuid(0xD, &a, &b, &c, &d);                                                       /* EBX: área para o XCR0 ligado */
    /* sob alguns hipervisores (WHPX) o XSETBV volta sem erro e o AVX não fica ligado: o CPUID 0Dh mostra a área sem ele */
    if (got != xcr0 || b < 832 || b > (u32)FPU_AREA) {
        __asm__ volatile("xsetbv" :: "c"(0), "a"(3u), "d"(0u));
        __asm__ volatile("mov %0, %%cr4" :: "r"(cr4));
        kprintf("fpu: o AVX não ficou ligado (XCR0 lido 0x%llx, área de %u bytes), FXSAVE\n", (unsigned long long)got, b);
        return;
    }
    g_use_xsave = 1;
    kprintf("fpu: XSAVE com AVX (XCR0 0x%llx, área de %u bytes)\n", (unsigned long long)got, b);
}
