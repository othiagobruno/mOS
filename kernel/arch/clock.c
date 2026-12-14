/* mOS — relógio monotônico de alta resolução (ns desde o boot), para mach_absolute_time e clock_gettime.
 *
 * Antes o único relógio dos processos era o SYS_TIME, em ms (tique do PIT): mach_absolute_time andava de 1 000 000 em
 * 1 000 000 e um intervalo menor que 1 ms media zero. No macOS x86 a timebase é 1/1 (ns) e o commpage dá o TSC
 * escalado sem syscall; aqui é igual:
 *   - TSC invariante (CPUID 0x80000007 EDX[8]): calibrado contra o HPET na subida (10 ms), ns = (tsc - tsc0) * mult >> 32.
 *     O processo recebe tsc0/mult (SYS_VMCTL MOS_VM_CLOCK, 1) e lê o rdtsc ele mesmo, sem entrar no kernel.
 *   - sem TSC invariante: o contador do HPET (MOS_VM_CLOCK, 0 vai pelo caminho rápido do int 0x80, sem a trava grande).
 *   - sem HPET: o tique de 1 ms, como antes.
 * A origem é o tique do PIT no momento da calibração. Desde então o timer_ticks() (ms do kernel, SYS_TIME) é este
 * relógio dividido por 10^6 (clock_ms): o SYS_TIME, os prazos do escalonador e o mach_absolute_time andam juntos,
 * e o tempo não atrasa quando interrupções do PIT se perdem. */
#include "kernel.h"
#include "syscall.h"

static u64 tsc0, base_ns, mult;
static int src;               /* 0 = tique do PIT, 1 = HPET, 2 = TSC */
static u64 hpet0;
static volatile int ready;    /* 1 depois do clock_init: antes, clock_ms() é o tique do PIT */
static volatile u64 last_ms;  /* maior valor já devolvido por clock_ms (monotônico entre núcleos) */
extern u64 pit_ticks(void);   /* arch/cpu.c: interrupções do PIT contadas em ms */

static inline u64 rdtsc_(void) { u32 lo, hi; __asm__ volatile("rdtsc" : "=a"(lo), "=d"(hi)); return (u64)hi << 32 | lo; }
static void cpuid_(u32 leaf, u32 r[4]) { __asm__ volatile("cpuid" : "=a"(r[0]), "=b"(r[1]), "=c"(r[2]), "=d"(r[3]) : "a"(leaf), "c"(0)); }

void clock_init(void) {
    u64 now_ms = pit_ticks();
    base_ns = now_ms * 1000000ull;
    extern bool hpet_64(void);
    u64 h0 = hpet_ns();
    if (h0 && hpet_64()) { src = 1; hpet0 = h0; }    /* o de 32 bits dá a volta: fica só para a calibração */
    u32 r[4];
    cpuid_(0x80000000u, r);
    bool inv = false;
    if (r[0] >= 0x80000007u) { cpuid_(0x80000007u, r); inv = (r[3] >> 8) & 1; }
    u64 hz = 0;
    if (inv && h0) {                          /* 10 ms do HPET contra o TSC */
        u64 c0 = rdtsc_(), t0 = hpet_ns(), t1;
        do t1 = hpet_ns(); while (t1 >= t0 && t1 - t0 < 10000000ull);
        u64 c1 = rdtsc_();
        if (t1 > t0) hz = (c1 - c0) * 1000000000ull / (t1 - t0);   /* t1 < t0: o HPET de 32 bits deu a volta */
    } else if (inv) {                         /* sem HPET: a folha 0x15 (cristal), quando informa */
        cpuid_(0, r);
        if (r[0] >= 0x15) { cpuid_(0x15, r); if (r[0] && r[1] && r[2]) hz = (u64)r[2] * r[1] / r[0]; }
    }
    if (hz >= 100000000ull) {
        tsc0 = rdtsc_();
        base_ns = pit_ticks() * 1000000ull;
        mult = (1000000000ull << 32) / hz;            /* 1e9 * 2^32 cabe em 64 bits: divisão sem __udivti3 */
        src = 2;
    }
    last_ms = base_ns / 1000000ull;
    __atomic_store_n(&ready, src != 0, __ATOMIC_RELEASE);
    kprintf("relógio: %s%s\n", src == 2 ? "TSC invariante" : src == 1 ? "HPET" : "tique de 1 ms",
            src == 2 ? "" : inv ? " (TSC invariante sem calibração)" : " (TSC não invariante)");
    if (src == 2) kprintf("relógio: TSC a %llu MHz, mach_absolute_time sem syscall\n", hz / 1000000);
}

u64 clock_ns(void) {
    if (src == 2) return base_ns + (u64)(((unsigned __int128)(rdtsc_() - tsc0) * mult) >> 32);
    if (src == 1) {
        u64 h = hpet_ns();
        if (h >= hpet0) return base_ns + (h - hpet0);
    }
    return pit_ticks() * 1000000ull;
}

/* ms desde o boot para o timer_ticks(). Nunca volta: o TSC de dois núcleos pode diferir de alguns ciclos, e quem
 * faz `timer_ticks() - t0` com o t0 lido no outro núcleo veria um valor perto de 2^64. */
u64 clock_ms(void) {
    if (!__atomic_load_n(&ready, __ATOMIC_ACQUIRE)) return pit_ticks();
    u64 v = clock_ns() / 1000000ull;
    u64 l = __atomic_load_n(&last_ms, __ATOMIC_RELAXED);
    while (v > l && !__atomic_compare_exchange_n(&last_ms, &l, v, true, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {}
    return v > l ? v : l;
}

void clock_params(mos_clock_t *c) {
    memset(c, 0, sizeof *c);
    c->source = (unsigned)src;
    c->tsc0 = tsc0;
    c->mult = mult;
    c->base_ns = base_ns;
    c->now_ns = clock_ns();
}
