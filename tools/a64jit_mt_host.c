/*
 * mOS — JIT arm64 com várias threads no hospedeiro x86_64 (Linux/macOS): busca de bloco sem J.lock.
 *
 * T threads rodam o mesmo laço arm64, que chama por BLR K funções curtas (movz x0, #i; ret) em passos de 8 bytes.
 * Com K = 8192 e o jc de 4096 entradas por thread, quase toda chamada é falta no jc: o despachante acha o bloco
 * pela tabela compartilhada (hash_find_lf) ou traduz com a J.lock. Ao mesmo tempo:
 *   - uma thread invalida faixas aleatórias da tabela de funções (a64_jit_invalidate), sem mudar o código:
 *     mata blocos que as outras acabaram de achar sem trava (corrida com kill_block);
 *   - uma thread reescreve a função 'fs' (adr x0, #g), invalida e só então publica g (release).
 * Cada thread confere, por chamada, que fs devolve pelo menos o g lido antes (LDAR; conta módulo 2^20): depois que
 * a invalidação terminou, ninguém pode rodar a tradução velha. E a soma das K funções por rodada tem de ser exata (um bloco de
 * outro pc daria soma errada).
 *
 *   cc -O2 -mcx16 -pthread -DA64_HAVE_JIT -DA64_HOST_TOOL -Iuserland/a64 tools/a64jit_mt_host.c \
 *      userland/a64/[a-z]*.c -lm -o build/a64jit_mt && build/a64jit_mt [threads] [rodadas] [estresse 1|0]
 * Saída 0 = tudo certo; imprime o tempo e os contadores do JIT (sem_trava, elo_adiado).
 */
#define _GNU_SOURCE
#include "../userland/a64/a64.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>

void *a64_host_jit_alloc(a64_u64 len) {
    void *p = mmap(NULL, (size_t)len, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    return p == MAP_FAILED ? NULL : p;
}
int a64_host_jit_wprotect(a64_u64 page, int protect) { (void)page; (void)protect; return 0; }
void a64_host_icache_inval(a64_cpu *c, a64_u64 addr, a64_u64 len) { (void)c; a64_invalidate(addr, len); }
void a64_host_yield(a64_cpu *c) { (void)c; }
a64_u64 a64_host_cntvct(void) { return 0; }

#define K 8192u
enum { R_BASE = 19, R_K = 20, R_ROUNDS = 21, R_ACC = 22, R_OUT = 23, R_I = 25, R_GEN = 26, R_FS = 27, R_BAD = 28 };

static uint32_t *g_code;                   /* [0, 8K): funções; depois fs; depois o laço */
static uint32_t *g_fs, *g_drv;
static _Atomic a64_u64 g_gen;              /* lido pelo guest com LDAR */
static _Atomic int g_done, g_go, g_ready;

static uint32_t movz(int rd, unsigned imm) { return 0xD2800000u | (imm & 0xFFFFu) << 5 | (unsigned)rd; }

/* adr x0, #g: x0 = fs + g. Versão de 20 bits numa palavra só (escrita atômica), contra os 16 do movz: uma thread
 * parada por mais de 2^19 versões daria falso positivo, e com 2^15 isso acontecia na máquina carregada */
static uint32_t adr0(unsigned g) { return 0x10000000u | (g & 3u) << 29 | ((g >> 2) & 0x7FFFFu) << 5; }

static void gen_code(void) {
    for (unsigned i = 0; i < K; i++) { g_code[2 * i] = movz(0, i); g_code[2 * i + 1] = 0xD65F03C0u; }
    g_fs = g_code + 2 * K;
    g_fs[0] = adr0(0);
    g_fs[1] = 0xD65F03C0u;
    uint32_t *d = g_drv = g_fs + 4, *loop_r, *loop_i;
    loop_r = d;
    *d++ = movz(R_I, 0);
    loop_i = d;
    *d++ = 0x8B000000u | R_I << 16 | 3u << 10 | R_BASE << 5 | 9;      /* add x9, x19, x25, lsl #3 */
    *d++ = 0xD63F0000u | 9u << 5;                                     /* blr x9 */
    *d++ = 0x8B000000u | 0u << 16 | R_ACC << 5 | R_ACC;               /* add x22, x22, x0 */
    *d++ = 0xC8DFFC00u | R_GEN << 5 | 1;                              /* ldar x1, [x26] */
    *d++ = 0xD63F0000u | R_FS << 5;                                   /* blr x27 */
    *d++ = 0xCB000000u | (unsigned)R_FS << 16 | 0u << 5 | 0;           /* sub x0, x0, x27 (g da tradução) */
    *d++ = 0xCB000000u | 1u << 16 | 0u << 5 | 2;                      /* sub x2, x0, x1 */
    *d++ = 0xF2400000u | 1u << 22 | 45u << 16 | 2u << 5 | 31;         /* tst x2, #0x80000 (velho: x0 - x1 < 0 mod 2^20) */
    *d++ = 0x9A800400u | R_BAD << 16 | 0u << 12 | R_BAD << 5 | R_BAD; /* cinc x28, x28, ne */
    *d++ = 0x91000400u | R_I << 5 | R_I;                              /* add x25, x25, #1 */
    *d++ = 0xEB000000u | R_K << 16 | R_I << 5 | 31;                   /* cmp x25, x20 */
    *d = 0x54000000u | (uint32_t)((loop_i - d) & 0x7FFFF) << 5 | 0xB; d++;   /* b.lt loop_i */
    *d++ = 0xF1000400u | R_ROUNDS << 5 | R_ROUNDS;                    /* subs x21, x21, #1 */
    *d = 0x54000000u | (uint32_t)((loop_r - d) & 0x7FFFF) << 5 | 0x1; d++;   /* b.ne loop_r */
    *d++ = 0xA9000000u | R_BAD << 10 | R_OUT << 5 | R_ACC;            /* stp x22, x28, [x23] */
    *d++ = 0xD4200000u;                                               /* brk #0 */
}

typedef struct { long rounds; a64_u64 out[2]; int rc; } job;

static void *run_thr(void *arg) {
    job *j = arg;
    a64_cpu *c = calloc(1, sizeof *c);
    c->pc = (a64_u64)(uintptr_t)g_drv;
    c->x[R_BASE] = (a64_u64)(uintptr_t)g_code;
    c->x[R_K] = K;
    c->x[R_ROUNDS] = (a64_u64)j->rounds;
    c->x[R_OUT] = (a64_u64)(uintptr_t)j->out;
    c->x[R_GEN] = (a64_u64)(uintptr_t)&g_gen;
    c->x[R_FS] = (a64_u64)(uintptr_t)g_fs;
    atomic_fetch_add(&g_ready, 1);
    while (!atomic_load(&g_go)) { }
    j->rc = a64_run(c, A64_ENGINE_JIT);
    a64_jit_thread_exit(c);
    free(c);
    return NULL;
}

/* freio das threads de estresse: sem ele o ritmo delas (e os chutes do kick_all) dependiam de quem ganhava a J.lock,
 * e o tempo total media o escalonador, não o JIT */
static void folga(void) { struct timespec ts = { 0, 20000 }; nanosleep(&ts, NULL); }

static void *inval_thr(void *arg) {
    (void)arg;
    unsigned s = 12345;
    while (!atomic_load(&g_go)) { }
    while (!atomic_load(&g_done)) {
        s = s * 1103515245u + 12345u;
        unsigned i = (s >> 8) % K, n = 1 + (s >> 4) % 64;
        if (i + n > K) n = K - i;
        a64_jit_invalidate((a64_u64)(uintptr_t)(g_code + 2 * i), 8ull * n);
        folga();
    }
    return NULL;
}

static long g_writes;
static void *smc_thr(void *arg) {
    (void)arg;
    while (!atomic_load(&g_go)) { }
    for (unsigned g = 1; !atomic_load(&g_done); g = (g + 1) & 0xFFFFFu) {
        __atomic_store_n(&g_fs[0], adr0(g), __ATOMIC_RELEASE);
        a64_jit_invalidate((a64_u64)(uintptr_t)g_fs, 4);
        atomic_store_explicit(&g_gen, g, memory_order_release);
        g_writes++;
        folga();
    }
    return NULL;
}

int main(int argc, char **argv) {
    int T = argc > 1 ? atoi(argv[1]) : 2;
    long rounds = argc > 2 ? atol(argv[2]) : 40;
    int estresse = argc > 3 ? atoi(argv[3]) : 1;   /* 0: só as threads de leitura (medida de desempenho) */
    if (T < 1 || T > 64) T = 2;
    g_code = mmap(NULL, 1 << 20, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (g_code == MAP_FAILED) return 2;
    gen_code();
    job *jobs = calloc((size_t)T, sizeof *jobs);
    pthread_t th[64], ti, ts;
    for (int i = 0; i < T; i++) { jobs[i].rounds = rounds; pthread_create(&th[i], NULL, run_thr, &jobs[i]); }
    if (estresse) {
        pthread_create(&ti, NULL, inval_thr, NULL);
        pthread_create(&ts, NULL, smc_thr, NULL);
    }
    while (atomic_load(&g_ready) < T) { }
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    atomic_store(&g_go, 1);
    for (int i = 0; i < T; i++) pthread_join(th[i], NULL);
    clock_gettime(CLOCK_MONOTONIC, &t1);
    atomic_store(&g_done, 1);
    if (estresse) {
        pthread_join(ti, NULL);
        pthread_join(ts, NULL);
    }

    const a64_u64 esperado = (a64_u64)rounds * ((a64_u64)K * (K - 1) / 2);
    int falhas = 0;
    for (int i = 0; i < T; i++) {
        if (jobs[i].rc != A64_EXIT_BRK) { printf("FALHA thread %d: saída %d\n", i, jobs[i].rc); falhas++; continue; }
        if (jobs[i].out[0] != esperado) {
            printf("FALHA thread %d: soma %llu, esperado %llu (bloco de outro pc)\n", i,
                   (unsigned long long)jobs[i].out[0], (unsigned long long)esperado);
            falhas++;
        }
        if (jobs[i].out[1]) {
            printf("FALHA thread %d: %llu chamadas de fs com a tradução velha depois da invalidação\n", i,
                   (unsigned long long)jobs[i].out[1]);
            falhas++;
        }
    }
    a64_jit_counters jc;
    a64_jit_counters_get(&jc);
    double ms = (double)(t1.tv_sec - t0.tv_sec) * 1e3 + (double)(t1.tv_nsec - t0.tv_nsec) / 1e6;
    printf("a64jit_mt: %d threads × %ld rodadas × %u chamadas em %.0f ms; blocos=%llu invalidados=%llu "
           "sem_trava=%llu elo_adiado=%llu escritas_fs=%ld\n", T, rounds, K, ms, (unsigned long long)jc.ntrans,
           (unsigned long long)jc.ninval, (unsigned long long)jc.nfast, (unsigned long long)jc.nlinkskip, g_writes);
    printf(falhas ? "a64jit_mt: FALHOU\n" : "a64jit_mt: ok\n");
    return falhas ? 1 : 0;
}
