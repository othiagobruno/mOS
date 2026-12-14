/*
 * mOS — teste de host da sigaltstack do tratador de sinal do runtime arm64 (userland/a64rt/sig.c, rt_host_signal).
 *
 * Caso: o VS Code arm64 terminava sem nenhuma linha no serial. Com o rsp do host ruim (um a64_jit_unwind que deixou
 * o rsp ímpar, um estouro), o kernel não tem onde montar o quadro do sinal e mata o processo sem que o tratador do
 * runtime rode ("sem pilha para entregar o sinal", kernel/proc/process.c). Agora cada thread do runtime registra uma
 * sigaltstack de A64RT_ALTSTACK dentro do próprio bloco da pilha do host (a64rt_altstack_lo, a64rt_abi.h) e o
 * tratador entra com SA_ONSTACK.
 *
 * Aqui o kernel é o do host (macOS ou Linux): o teste confere o leiaute do bloco com o rt_thread_t de verdade
 * (rt.h), e que, numa thread cuja pilha é o bloco, uma falta com o rsp do host inválido (página ausente, rsp ímpar,
 * endereço não canônico) ainda chega a um tratador SA_ONSTACK, que acha a thread pelo rt_self() (rsp & ~(HSTACK-1))
 * a partir da sigaltstack, reporta o rip e o rsp da falta e retoma. Controle: num filho, sem sigaltstack, a mesma
 * falta não chega ao tratador (o caso antigo; no Linux o kernel mata, no Rosetta 2 o filho fica preso na falta e o
 * pai o encerra). Não executa o a64rt nem o kernel do mOS.
 *
 *   tools/a64host-testes.sh compila e roda (macOS: clang -arch x86_64; Linux: zig cc).
 */
#define _GNU_SOURCE
#include "../userland/a64rt/rt.h"
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/wait.h>
#ifdef __APPLE__
#include <sys/ucontext.h>
#else
#include <ucontext.h>
#endif
#include <unistd.h>

#ifdef __APPLE__
#define UC_RSP(uc) ((uc)->uc_mcontext->__ss.__rsp)
#define UC_RIP(uc) ((uc)->uc_mcontext->__ss.__rip)
#else
#define UC_RSP(uc) ((uc)->uc_mcontext.gregs[REG_RSP])
#define UC_RIP(uc) ((uc)->uc_mcontext.gregs[REG_RIP])
#endif

static int falhas;
#define CHECK(nome, cond) do { \
    if (cond) printf("ok   %s\n", nome); \
    else { printf("FALHA %s (linha %d)\n", nome, __LINE__); falhas++; } \
    fflush(stdout); \
} while (0)

static rt_thread_t *g_T;
static u64 g_alt_lo;
static volatile u64 g_rsp_ok;

/* o que o tratador viu */
static volatile int g_sig, g_self_ok, g_na_alt, g_rodou;
static volatile u64 g_rsp_visto, g_rip_visto;

extern char altt_falta[] __asm__("altt_falta");
extern char altt_volta[] __asm__("altt_volta");

/* troca o rsp por `ruim` e escreve nele: a falta acontece com o rsp do host inválido */
static __attribute__((noinline)) void falta_com_rsp(u64 ruim) {
    __asm__ volatile(
        "mov %%rsp, %[ok]\n\t"
        "mov %[r], %%rsp\n\t"
        ".globl altt_falta\n"
        "altt_falta:\n\t"
        "movq $0x5a, (%%rsp)\n\t"
        ".globl altt_volta\n"
        "altt_volta:\n\t"
        "mov %[ok], %%rsp\n\t"
        : [ok] "+m"(g_rsp_ok)
        : [r] "r"(ruim)
        : "memory");
}

static void tratador(int sig, siginfo_t *si, void *vuc) {
    ucontext_t *uc = vuc;
    rt_thread_t *T = rt_self();                         /* o mesmo cálculo do rt_host_signal */
    u64 sp = (u64)__builtin_frame_address(0);
    (void)si;
    g_rodou = 1;
    g_sig = sig;
    g_self_ok = T == g_T && T->magic == RT_THREAD_MAGIC && T->self == T;
    g_na_alt = g_alt_lo && sp >= g_alt_lo && sp < g_alt_lo + A64RT_ALTSTACK;
    g_rsp_visto = (u64)UC_RSP(uc);
    g_rip_visto = (u64)UC_RIP(uc);
    char m[160];
    int n = snprintf(m, sizeof m, "  tratador: sinal %d, rip 0x%llx, rsp do host 0x%llx, rt_self %s\n", sig,
                     (unsigned long long)g_rip_visto, (unsigned long long)g_rsp_visto, g_self_ok ? "ok" : "errado");
    ssize_t w = write(1, m, (size_t)n);
    (void)w;
    UC_RSP(uc) = g_rsp_ok;
    UC_RIP(uc) = (u64)altt_volta;
}

static void instala(int onstack) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = tratador;
    sa.sa_flags = SA_SIGINFO | (onstack ? SA_ONSTACK : 0);
    sigfillset(&sa.sa_mask);                            /* como o h.mask = ~0 do runtime */
    sigaction(SIGSEGV, &sa, 0);
    sigaction(SIGBUS, &sa, 0);
}

static const u64 casos[] = {0x1000, 0xdead0003, 0x8000000000000000ULL};
static const char *const nomes[] = {"página ausente", "ímpar e ausente", "não canônico"};

static void *na_pilha_do_bloco(void *arg) {
    (void)arg;
    stack_t ss;
    memset(&ss, 0, sizeof ss);
    ss.ss_sp = (void *)g_alt_lo;
    ss.ss_size = A64RT_ALTSTACK;
    CHECK("sigaltstack no bloco aceita", sigaltstack(&ss, 0) == 0);
    CHECK("a thread roda na pilha do bloco (rt_self)", rt_self() == g_T);
    for (unsigned i = 0; i < sizeof casos / sizeof casos[0]; i++) {
        g_rodou = 0; g_self_ok = 0; g_na_alt = 0; g_rsp_visto = 0; g_rip_visto = 0;
        falta_com_rsp(casos[i]);
        char nome[160];
        snprintf(nome, sizeof nome, "rsp %s (0x%llx): o tratador rodou", nomes[i], (unsigned long long)casos[i]);
        CHECK(nome, g_rodou && (g_sig == SIGSEGV || g_sig == SIGBUS));
        snprintf(nome, sizeof nome, "rsp %s: tratador na sigaltstack e rt_self() acha a thread", nomes[i]);
        CHECK(nome, g_na_alt && g_self_ok);
        snprintf(nome, sizeof nome, "rsp %s: o quadro traz o rip e o rsp da falta", nomes[i]);
        CHECK(nome, g_rsp_visto == casos[i] && g_rip_visto == (u64)altt_falta);
    }
    return 0;
}

int main(void) {
    /* leiaute: rt_thread_t na base, a sigaltstack logo depois, a pilha do host no resto */
    u64 lo = a64rt_altstack_lo(0, sizeof(rt_thread_t));
    CHECK("sigaltstack depois do rt_thread_t, em 4 KiB", lo >= sizeof(rt_thread_t) && (lo & 0xFFF) == 0);
    CHECK("sigaltstack de pelo menos 32 KiB (MINSIGSTKSZ do kernel)", A64RT_ALTSTACK >= 32768);
    CHECK("sobra pelo menos meia pilha do host", lo + A64RT_ALTSTACK <= A64RT_HSTACK / 2);

    /* controle: sem sigaltstack, a mesma falta não chega ao tratador e o processo morre pelo sinal */
    int fd[2];
    if (pipe(fd) != 0) { perror("pipe"); return 2; }
    pid_t pid = fork();
    if (pid == 0) {
        close(fd[0]);
        instala(0);
        g_alt_lo = 0;
        falta_com_rsp(0x1000);
        if (g_rodou) { ssize_t w = write(fd[1], "X", 1); (void)w; }
        _exit(0);
    }
    close(fd[1]);
    /* sob o Rosetta 2 a falta sem pilha não mata: o filho repete a falta sem fim (nem um alarme tem onde ser
     * entregue). Depois de 5 s, o pai encerra com SIGKILL; nos dois casos o tratador não rodou. */
    int st = 0, preso = 0;
    for (int i = 0; i < 500 && waitpid(pid, &st, WNOHANG) == 0; i++) usleep(10000);
    if (waitpid(pid, &st, WNOHANG) == 0) { preso = 1; kill(pid, SIGKILL); waitpid(pid, &st, 0); }
    char b = 0;
    ssize_t r = read(fd[0], &b, 1);
    close(fd[0]);
    printf("  controle: filho %s (sinal %d)\n", preso ? "preso na falta, encerrado pelo pai" : "morto pela falta",
           WIFSIGNALED(st) ? WTERMSIG(st) : -1);
    CHECK("controle sem SA_ONSTACK: o tratador não roda (o filho morre ou fica preso na falta)", WIFSIGNALED(st) && r <= 0);

    /* bloco de A64RT_HSTACK alinhado ao próprio tamanho, como o alloc_hstack do runtime */
    u64 raw = (u64)mmap(0, 2 * A64RT_HSTACK, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (raw == (u64)MAP_FAILED) { perror("mmap"); return 2; }
    u64 blk = (raw + A64RT_HSTACK - 1) & ~(A64RT_HSTACK - 1);
    g_T = (rt_thread_t *)blk;
    memset(g_T, 0, sizeof *g_T);
    g_T->magic = RT_THREAD_MAGIC;
    g_T->self = g_T;
    g_alt_lo = a64rt_altstack_lo(blk, sizeof *g_T);
    instala(1);

    pthread_attr_t at;
    pthread_attr_init(&at);
    u64 pilha = g_alt_lo + A64RT_ALTSTACK;              /* a pilha do host da thread: do fim da sigaltstack ao topo */
    pthread_attr_setstack(&at, (void *)pilha, blk + A64RT_HSTACK - pilha);
    pthread_t th;
    if (pthread_create(&th, &at, na_pilha_do_bloco, 0) != 0) { perror("pthread_create"); return 2; }
    pthread_join(th, 0);
    printf("%s\n", falhas ? "a64rt_altstack: FALHOU" : "a64rt_altstack: tudo ok");
    return falhas ? 1 : 0;
}
