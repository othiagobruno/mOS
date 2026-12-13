/*
 * mOS — oráculo de hardware do tradutor arm64: o interpretador (userland/a64) contra o próprio processador Apple
 * Silicon, em EL0 do macOS. Cada caso é uma instrução, um estado inicial aleatório (x0..x30, sp, NZCV, FPCR, FPSR,
 * v0..v31) e 48 KiB de memória com padrão determinístico. A instrução roda uma vez no interpretador e uma vez de
 * verdade, numa página MAP_JIT no mesmo endereço, e os dois estados finais e a memória são comparados.
 *
 *   clang -O2 -o /tmp/a64hw tools/a64hw_host.c userland/a64/a64_fp.c userland/a64/a64_xmon.c \
 *       userland/a64/engine.c userland/a64/interp*.c
 *   /tmp/a64hw [--casos N] [--semente S] [--exemplos K] [--extras] [--listar] [grupo...]   # sem grupo = todos
 *   (--extras mostra também exemplos do que o hardware executa e o mOS dá UDF; grupo aceita prefixo com '*')
 *
 * Só no macOS arm64 (no Apple Silicon). Não substitui o oráculo QEMU (tools/a64oracle): o processador tem recursos
 * que o mOS não anuncia (o que ele executa e nós damos UDF aparece numa coluna própria, não como divergência), e o
 * comportamento IMPLEMENTATION DEFINED é o deste chip. O que fica de fora, e por quê:
 *  - desvios, exceções e instruções de sistema (o caso precisa cair na instrução seguinte; MRS lê contadores);
 *  - exclusivos (o monitor do hardware pode falhar à toa) e PAC (o macOS liga as chaves; o mOS anuncia o
 *    algoritmo "identidade"): os opcodes PAC/AUT/XPAC do 1 fonte e os LDRAA/LDRAB contam como "pulados";
 *  - CONSTRAINED UNPREDICTABLE (writeback com Rn == Rt, LDP com Rt == Rt2): o interpretador segue a escolha
 *    documentada em interp_int_ls.c e este chip dá UDF; contam como "pulados";
 *  - PACGA, pelo mesmo motivo do PAC;
 *  - x18: o macOS reserva e zera o registrador na troca de contexto; entra como 0 e não é comparado;
 *  - casos em que o interpretador muda o sp (pré/pós-índice na base sp): o epílogo guarda x16/x17 em [sp-16, sp),
 *    então esses 16 bytes ficam fora da comparação e o sp não pode andar.
 * O interpretador roda neste host sem o TSO do x86: vale para uma thread (é o que os casos usam).
 */
#include <errno.h>
#include <libkern/OSCacheControl.h>
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/ucontext.h>
#include <time.h>
#include <unistd.h>
#include "../userland/a64/a64.h"
#include "../userland/a64/a64_xmon.h"

#if !defined(__aarch64__) || !defined(__APPLE__)
#error "a64hw_host: só no macOS arm64"
#endif

/* ---------------------------------------------------------------- ganchos do interpretador */
a64_u64 a64_host_cntvct(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (a64_u64)ts.tv_sec * A64_CNTFRQ + (a64_u64)ts.tv_nsec * (A64_CNTFRQ / 1000000) / 1000;
}
void a64_host_icache_inval(a64_cpu *c, a64_u64 addr, a64_u64 len) { (void)c; (void)addr; (void)len; }
void a64_host_yield(a64_cpu *c) { (void)c; }

/* ---------------------------------------------------------------- estado trocado com o código gerado */
typedef struct {
    a64_u64 x[31];
    a64_u64 sp;     /* 248 */
    a64_u64 nzcv;   /* 256 */
    a64_u64 fpcr;   /* 264 */
    a64_u64 fpsr;   /* 272 */
    a64_u64 pad;
    a64_vreg v[32]; /* 288 */
} hw_st;
_Static_assert(__builtin_offsetof(hw_st, sp) == 248, "layout");
_Static_assert(__builtin_offsetof(hw_st, nzcv) == 256, "layout");
_Static_assert(__builtin_offsetof(hw_st, v) == 288, "layout");

/* página de código (16 KiB): prólogo em 0, instrução em SLOT, epílogo em EPI, literais em LIT */
#define CODE_SZ  0x4000u
#define SLOT     0x2000u
#define EPI      0x3000u
#define LIT      0x3800u
#define TRAP     0xD4214C80u   /* brk #0xA64 */

/* memória dos casos: 48 KiB RW, ponteiros e sp no meio; o resto do bloco de 64 KiB fica sem acesso */
#define MEM_SZ   0xC000u
#define MEM_MAP  0x10000u

a64_u64 g_host_sp, g_host_fpcr;
static volatile sig_atomic_t g_in_hw, g_in_interp;
static volatile int g_sig;
static volatile a64_u64 g_sig_addr, g_sig_pc;
static sigjmp_buf g_jb;

void hw_enter(void *code);
void hw_resume(void);
__asm__(
    ".text\n.p2align 2\n.globl _hw_enter\n_hw_enter:\n"
    "  sub sp, sp, #176\n"
    "  stp x19, x20, [sp, #0]\n  stp x21, x22, [sp, #16]\n  stp x23, x24, [sp, #32]\n"
    "  stp x25, x26, [sp, #48]\n  stp x27, x28, [sp, #64]\n  stp x29, x30, [sp, #80]\n"
    "  stp d8, d9, [sp, #96]\n  stp d10, d11, [sp, #112]\n  stp d12, d13, [sp, #128]\n  stp d14, d15, [sp, #144]\n"
    "  adrp x1, _g_host_sp@PAGE\n  add x1, x1, _g_host_sp@PAGEOFF\n  mov x2, sp\n  str x2, [x1]\n"
    "  adrp x1, _g_host_fpcr@PAGE\n  add x1, x1, _g_host_fpcr@PAGEOFF\n  mrs x2, fpcr\n  str x2, [x1]\n"
    "  br x0\n"
    ".globl _hw_resume\n_hw_resume:\n"
    "  adrp x1, _g_host_sp@PAGE\n  add x1, x1, _g_host_sp@PAGEOFF\n  ldr x2, [x1]\n  mov sp, x2\n"
    "  adrp x1, _g_host_fpcr@PAGE\n  add x1, x1, _g_host_fpcr@PAGEOFF\n  ldr x2, [x1]\n  msr fpcr, x2\n"
    "  ldp x19, x20, [sp, #0]\n  ldp x21, x22, [sp, #16]\n  ldp x23, x24, [sp, #32]\n"
    "  ldp x25, x26, [sp, #48]\n  ldp x27, x28, [sp, #64]\n  ldp x29, x30, [sp, #80]\n"
    "  ldp d8, d9, [sp, #96]\n  ldp d10, d11, [sp, #112]\n  ldp d12, d13, [sp, #128]\n  ldp d14, d15, [sp, #144]\n"
    "  add sp, sp, #176\n  ret\n");

/* ---------------------------------------------------------------- montador mínimo */
static uint32_t *g_code;
static unsigned g_pc;   /* em palavras */
static void emit(uint32_t w) { g_code[g_pc++] = w; }
static uint32_t ldr_lit(unsigned rt, unsigned from, unsigned to) { return 0x58000000u | ((((to - from) / 4) & 0x7FFFFu) << 5) | rt; }
static uint32_t ldr_x(unsigned rt, unsigned rn, unsigned off) { return 0xF9400000u | ((off / 8) << 10) | (rn << 5) | rt; }
static uint32_t str_x(unsigned rt, unsigned rn, unsigned off) { return 0xF9000000u | ((off / 8) << 10) | (rn << 5) | rt; }
static uint32_t ldp_x(unsigned a, unsigned b, unsigned rn, int off) { return 0xA9400000u | (((unsigned)(off / 8) & 0x7F) << 15) | (b << 10) | (rn << 5) | a; }
static uint32_t stp_x(unsigned a, unsigned b, unsigned rn, int off) { return 0xA9000000u | (((unsigned)(off / 8) & 0x7F) << 15) | (b << 10) | (rn << 5) | a; }
static uint32_t ldp_q(unsigned a, unsigned b, unsigned rn, int off) { return 0xAD400000u | (((unsigned)(off / 16) & 0x7F) << 15) | (b << 10) | (rn << 5) | a; }
static uint32_t stp_q(unsigned a, unsigned b, unsigned rn, int off) { return 0xAD000000u | (((unsigned)(off / 16) & 0x7F) << 15) | (b << 10) | (rn << 5) | a; }

static a64_u64 *lit64(unsigned off) { return (a64_u64 *)((char *)g_code + off); }

/* prólogo (carrega o estado de *in), b para o epílogo depois do SLOT, epílogo (grava em *out e volta ao hw_resume) */
static void build_page(hw_st *in, hw_st *out) {
    for (unsigned i = 0; i < CODE_SZ / 4; i++) g_code[i] = TRAP;
    *lit64(LIT) = (a64_u64)(uintptr_t)in;
    *lit64(LIT + 8) = (a64_u64)(uintptr_t)out;
    *lit64(LIT + 16) = (a64_u64)(uintptr_t)&hw_resume;
    g_pc = 0;
    emit(ldr_lit(17, 0, LIT));
    emit(ldr_x(16, 17, 256)); emit(0xD51B4200u | 16);   /* msr nzcv, x16 */
    emit(ldr_x(16, 17, 264)); emit(0xD51B4400u | 16);   /* msr fpcr, x16 */
    emit(ldr_x(16, 17, 272)); emit(0xD51B4420u | 16);   /* msr fpsr, x16 */
    for (unsigned q = 0; q < 32; q += 2) emit(ldp_q(q, q + 1, 17, 288 + 16 * (int)q));
    emit(ldr_x(16, 17, 248)); emit(0x9100021Fu);        /* mov sp, x16 */
    for (unsigned r = 0; r < 30; r += 2) if (r != 16) emit(ldp_x(r, r + 1, 17, 8 * (int)r));
    emit(ldr_x(30, 17, 240));
    emit(ldp_x(16, 17, 17, 128));                        /* por último: x17 é a base e o destino (sem writeback) */
    emit(0x14000000u | (((SLOT / 4) - g_pc) & 0x3FFFFFFu));   /* b SLOT */
    g_code[SLOT / 4 + 1] = 0x14000000u | (((EPI - SLOT - 4) / 4) & 0x3FFFFFFu);   /* depois da instrução: b EPI */
    g_pc = EPI / 4;
    emit(stp_x(16, 17, 31, -16));                        /* x16/x17 do guest em [sp-16, sp) */
    emit(ldr_lit(17, EPI + 4, LIT + 8));
    for (unsigned r = 0; r < 16; r += 2) emit(stp_x(r, r + 1, 17, 8 * (int)r));
    emit(ldp_x(0, 1, 31, -16));
    emit(stp_x(0, 1, 17, 128));
    for (unsigned r = 18; r < 30; r += 2) emit(stp_x(r, r + 1, 17, 8 * (int)r));
    emit(str_x(30, 17, 240));
    emit(0x910003E0u); emit(str_x(0, 17, 248));          /* mov x0, sp */
    emit(0xD53B4200u); emit(str_x(0, 17, 256));          /* mrs x0, nzcv */
    emit(0xD53B4400u); emit(str_x(0, 17, 264));          /* mrs x0, fpcr */
    emit(0xD53B4420u); emit(str_x(0, 17, 272));          /* mrs x0, fpsr */
    for (unsigned q = 0; q < 32; q += 2) emit(stp_q(q, q + 1, 17, 288 + 16 * (int)q));
    emit(ldr_lit(16, g_pc * 4, LIT + 16));
    emit(0xD61F0200u);                                   /* br x16 */
}

/* ---------------------------------------------------------------- sinais */
static void on_sig(int sig, siginfo_t *si, void *ud) {
    ucontext_t *uc = ud;
    if (g_in_hw) {
        g_sig = sig;
        g_sig_addr = (a64_u64)(uintptr_t)si->si_addr;
        g_sig_pc = uc->uc_mcontext->__ss.__pc;
        g_in_hw = 0;
        uc->uc_mcontext->__ss.__pc = (a64_u64)(uintptr_t)&hw_resume;
        return;
    }
    if (g_in_interp) {
        g_sig = sig;
        g_sig_addr = (a64_u64)(uintptr_t)si->si_addr;
        g_in_interp = 0;
        siglongjmp(g_jb, 1);
    }
    signal(sig, SIG_DFL);
    raise(sig);
}

/* ---------------------------------------------------------------- grupos (máscaras do tools/a64fuzz.c) */
typedef struct { const char *nome; uint32_t mask, val; } grupo_t;
static const grupo_t grupos[] = {
    { "dp.pcrel", 0x1F000000, 0x10000000 },
    { "dp.addsub_imm", 0x1F800000, 0x11000000 },
    { "dp.logic_imm", 0x1F800000, 0x12000000 },
    { "dp.movewide", 0x1F800000, 0x12800000 },
    { "dp.bitfield", 0x1F800000, 0x13000000 },
    { "dp.extract", 0x1F800000, 0x13800000 },
    { "simd.ls_mult", 0xBFBF0000, 0x0C000000 },
    { "simd.ls_mult_post", 0xBFA00000, 0x0C800000 },
    { "simd.ls_single", 0xBF9F0000, 0x0D000000 },
    { "simd.ls_single_post", 0xBF800000, 0x0D800000 },
    { "ls.rcpc_unscaled", 0x3F200C00, 0x19000000 },
    { "ls.literal", 0x3F000000, 0x18000000 },
    { "simd.ls_literal", 0x3F000000, 0x1C000000 },
    { "ls.pair", 0x3E000000, 0x28000000 },
    { "simd.ls_pair", 0x3E000000, 0x2C000000 },
    { "ls.imm9", 0x3F200000, 0x38000000 },
    { "simd.ls_imm9", 0x3F200000, 0x3C000000 },
    { "ls.atomic", 0x3F200C00, 0x38200000 },
    { "ls.regoff", 0x3F200C00, 0x38200800 },
    { "simd.ls_regoff", 0x3F200C00, 0x3C200800 },
    { "ls.uimm", 0x3F000000, 0x39000000 },
    { "simd.ls_uimm", 0x3F000000, 0x3D000000 },
    { "dp.2src", 0x5FE00000, 0x1AC00000 },
    { "dp.1src", 0x5FE00000, 0x5AC00000 },
    { "dp.logic_reg", 0x1F000000, 0x0A000000 },
    { "dp.addsub_shift", 0x1F200000, 0x0B000000 },
    { "dp.addsub_ext", 0x1F200000, 0x0B200000 },
    { "dp.adc", 0x1FE0FC00, 0x1A000000 },
    { "dp.rmif", 0x1FE07C00, 0x1A000400 },
    { "dp.setf", 0x1FE03C00, 0x1A000800 },
    { "dp.ccmp_reg", 0x1FE00800, 0x1A400000 },
    { "dp.ccmp_imm", 0x1FE00800, 0x1A400800 },
    { "dp.csel", 0x1FE00000, 0x1A800000 },
    { "dp.3src", 0x1F000000, 0x1B000000 },
    { "fp.fixed", 0x5F200000, 0x1E000000 },
    { "fp.int", 0x5F20FC00, 0x1E200000 },
    { "fp.1src", 0x5F207C00, 0x1E204000 },
    { "fp.cmp", 0x5F203C00, 0x1E202000 },
    { "fp.imm", 0x5F201C00, 0x1E201000 },
    { "fp.ccmp", 0x5F200C00, 0x1E200400 },
    { "fp.2src", 0x5F200C00, 0x1E200800 },
    { "fp.csel", 0x5F200C00, 0x1E200C00 },
    { "fp.3src", 0x5F000000, 0x1F000000 },
    { "crypto.aes", 0xFF3E0C00, 0x4E280800 },
    { "crypto.sha3reg", 0xFF208C00, 0x5E000000 },
    { "crypto.sha2reg", 0xFF3E0C00, 0x5E280800 },
    { "crypto.sha512_3", 0xFFE0B000, 0xCE608000 },
    { "crypto.4reg", 0xFF808000, 0xCE000000 },
    { "crypto.xar", 0xFFE00000, 0xCE800000 },
    { "crypto.sha512_2", 0xFFFFF000, 0xCEC08000 },
    { "simds.copy", 0xDFE08400, 0x5E000400 },
    { "simds.3same_fp16", 0xDF60C400, 0x5E400400 },
    { "simds.2misc_fp16", 0xDF7E0C00, 0x5E780800 },
    { "simds.3same_extra", 0xDF208400, 0x5E008400 },
    { "simds.2misc", 0xDF3E0C00, 0x5E200800 },
    { "simds.pairwise", 0xDF3E0C00, 0x5E300800 },
    { "simds.3diff", 0xDF200C00, 0x5E200000 },
    { "simds.3same", 0xDF200400, 0x5E200400 },
    { "simds.shift", 0xDF800400, 0x5F000400 },
    { "simds.indexed", 0xDF000400, 0x5F000000 },
    { "simdv.tbl", 0xBF208C00, 0x0E000000 },
    { "simdv.perm", 0xBF208C00, 0x0E000800 },
    { "simdv.ext", 0xBF208400, 0x2E000000 },
    { "simdv.copy", 0x9FE08400, 0x0E000400 },
    { "simdv.3same_fp16", 0x9F60C400, 0x0E400400 },
    { "simdv.2misc_fp16", 0x9F7E0C00, 0x0E780800 },
    { "simdv.3same_extra", 0x9F208400, 0x0E008400 },
    { "simdv.2misc", 0x9F3E0C00, 0x0E200800 },
    { "simdv.across", 0x9F3E0C00, 0x0E300800 },
    { "simdv.3diff", 0x9F200C00, 0x0E200000 },
    { "simdv.3same", 0x9F200400, 0x0E200400 },
    { "simdv.modimm", 0x9FF80400, 0x0F000400 },
    { "simdv.shift", 0x9F800400, 0x0F000400 },
    { "simdv.indexed", 0x9F000400, 0x0F000000 },
};
#define NGRUPOS (sizeof grupos / sizeof grupos[0])

static uint64_t rs = 0x9E3779B97F4A7C15ull;
static uint64_t rnd(void) { rs ^= rs >> 12; rs ^= rs << 25; rs ^= rs >> 27; return rs * 0x2545F4914F6CDD1Dull; }

static uint64_t especial(void) {
    static const uint64_t v[] = { 0, 1, 2, 0x7F, 0x80, 0xFF, 0x7FFF, 0x8000, 0xFFFF, 0x7FFFFFFF, 0x80000000,
        0xFFFFFFFF, 0x100000000ull, 0x7FFFFFFFFFFFFFFFull, 0x8000000000000000ull, ~0ull, 63, 64, 31, 32 };
    return v[rnd() % (sizeof v / sizeof v[0])];
}
/* valores FP especiais por lane (f16/f32/f64): zeros, subnormais, infinitos, NaN quieto e sinalizador, 1, máximos */
static uint64_t especial_fp(void) {
    static const uint64_t v[] = { 0x0000000000000000ull, 0x8000000000000000ull, 0x0000000000000001ull,
        0x000FFFFFFFFFFFFFull, 0x7FF0000000000000ull, 0xFFF0000000000000ull, 0x7FF8000000000000ull,
        0x7FF4000000000001ull, 0x3FF0000000000000ull, 0x7FEFFFFFFFFFFFFFull, 0x0010000000000000ull,
        0x7F8000007FC00000ull, 0x7FA0000100000001ull, 0x3F80000080800000ull, 0x007FFFFF7F7FFFFFull,
        0x7C007E007D003C00ull, 0x0001000003FF7BFFull, 0xFC00FE0080000400ull };
    return v[rnd() % (sizeof v / sizeof v[0])];
}

static uint8_t *g_mem;     /* MEM_SZ bytes RW */
static uint8_t g_mem0[MEM_SZ], g_mem_i[MEM_SZ];

static void estado(hw_st *s) {
    memset(s, 0, sizeof *s);
    a64_u64 base = (a64_u64)(uintptr_t)g_mem;
    for (int i = 0; i < 31; i++) {
        unsigned k = rnd() % 4;
        if (k == 0) s->x[i] = especial();
        else if (k == 1) s->x[i] = base + 0x4000 + (rnd() % 0x4000);   /* ponteiro no meio da memória */
        else if (k == 2) s->x[i] = rnd() % 4096;
        else s->x[i] = rnd();
    }
    s->x[18] = 0;
    s->sp = (base + 0x5000 + (rnd() % 0x2000)) & ~15ull;
    s->nzcv = (rnd() & 0xF) << 28;
    s->fpcr = 0;
    if (rnd() % 2) s->fpcr = (rnd() % 4) << 22 | (rnd() % 2) << 24 | (rnd() % 2) << 25 | (rnd() % 2) << 19 | (rnd() % 2) << 26;
    s->fpsr = rnd() % 4 ? 0 : (rnd() & (A64_FPSR_MASK & ~0xF0000000u));
    for (int i = 0; i < 32; i++)
        for (int j = 0; j < 2; j++) s->v[i].d[j] = rnd() % 3 ? rnd() : especial_fp();
}

static int is_pac_1src(uint32_t w) { return (w & 0x5FE00000u) == 0x5AC00000u && ((w >> 16) & 0x1F) == 1; }
static int is_pac_ls(uint32_t w) { return (w & 0x3F200400u) == 0x38200400u; }   /* LDRAA/LDRAB */
static int is_pacga(uint32_t w) { return (w & 0xFFE0FC00u) == 0x9AC03000u; }

/* CONSTRAINED UNPREDICTABLE com escolha documentada no topo de userland/a64/interp_int_ls.c, diferente da deste
 * chip (que dá UDF): writeback com Rn == Rt (ou Rt2) e Rn != SP, e LDP com Rt == Rt2. */
static int is_unpred(uint32_t w) {
    unsigned rt = w & 31, rn = (w >> 5) & 31, rt2 = (w >> 10) & 31, v = (w >> 26) & 1;
    if ((w & 0x3F200000u) == 0x38000000u && !v) {                    /* ls.imm9: 01 pós, 11 pré */
        unsigned m = (w >> 10) & 3;
        return (m == 1 || m == 3) && rn == rt && rn != 31;
    }
    if ((w & 0x3A000000u) == 0x28000000u) {                          /* pares, inteiros e SIMD */
        unsigned m = (w >> 23) & 3, l = (w >> 22) & 1;
        if (l && rt == rt2) return 1;
        if (!v && (m == 1 || m == 3) && rn != 31 && (rn == rt || rn == rt2)) return 1;
    }
    return 0;
}

/* puxa a amostra para o que executa (como o vicia do a64fuzz_host.c); 1 em 4 fica crua */
static uint32_t vicia(const grupo_t *g, uint32_t w, hw_st *st) {
    if (!strcmp(g->nome, "ls.literal") || !strcmp(g->nome, "simd.ls_literal")) {
        /* o alvo fica na página de código (igual nas duas execuções); fora dela o load leria memória do harness */
        int32_t alvo = (int32_t)(rnd() % ((CODE_SZ - 16) / 4)) * 4 - (int32_t)SLOT;
        w = (w & ~(0x7FFFFu << 5)) | (((uint32_t)(alvo / 4) & 0x7FFFFu) << 5);
        return w;
    }
    if (rnd() % 4 == 0) return w;
    if (!strcmp(g->nome, "dp.1src")) {
        w &= ~((1u << 29) | (0x1Fu << 16) | (0x3Fu << 10));
        w |= (uint32_t)(rnd() % 8) << 10;
    } else if (!strcmp(g->nome, "dp.2src")) {
        static const uint8_t op[] = { 2, 3, 8, 9, 10, 11, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27 };
        w &= ~((1u << 29) | (0x3Fu << 10));
        w |= (uint32_t)op[rnd() % sizeof op] << 10;
    }
    if (((w >> 25) & 5) == 4) {
        unsigned rn = (w >> 5) & 31;
        a64_u64 p = (a64_u64)(uintptr_t)g_mem + 0x4000 + (rnd() % 0x4000);
        if (rnd() % 2) p &= ~15ull;
        if (rn == 31) st->sp = p & ~15ull; else if (rn != 18) st->x[rn] = p;
    }
    return w;
}

static void fill_mem(uint64_t seed) {
    uint64_t z = seed | 1;
    for (unsigned i = 0; i < MEM_SZ; i += 8) { z ^= z << 13; z ^= z >> 7; z ^= z << 17; memcpy(g_mem0 + i, &z, 8); }
}

/* ---------------------------------------------------------------- execução */
enum { RS_OK, RS_UDF, RS_FAULT, RS_OTHER };

static int run_interp(const hw_st *in, hw_st *out, a64_u64 pc) {
    static a64_cpu cpu __attribute__((aligned(64)));
    a64_cpu *c = &cpu;
    memset(c, 0, sizeof *c);
    a64_xmon_release(c);
    memcpy(c->x, in->x, sizeof in->x);
    c->x[31] = in->sp;
    c->nzcv = (a64_u32)in->nzcv;
    c->fpcr = (a64_u32)in->fpcr;
    c->fpsr = (a64_u32)in->fpsr;
    memcpy(c->v, in->v, sizeof in->v);
    c->pc = pc;
    int r;
    g_sig = 0;
    if (sigsetjmp(g_jb, 1)) r = A64_EXIT_FAULT;
    else {
        g_in_interp = 1;
        r = a64_interp_step(c);
        g_in_interp = 0;
    }
    memset(out, 0, sizeof *out);
    memcpy(out->x, c->x, sizeof out->x);
    out->sp = c->x[31];
    out->nzcv = c->nzcv;
    out->fpcr = c->fpcr;
    out->fpsr = c->fpsr;
    memcpy(out->v, c->v, sizeof c->v);
    if (r == A64_NEXT) return RS_OK;
    if (r == A64_EXIT_UDF) return RS_UDF;
    if (r == A64_EXIT_FAULT) return RS_FAULT;
    return RS_OTHER;
}

static int run_hw(hw_st *in, hw_st *out) {
    memset(out, 0, sizeof *out);
    g_sig = 0;
    g_in_hw = 1;
    hw_enter(g_code);
    g_in_hw = 0;
    if (!g_sig) return RS_OK;
    if (g_sig == SIGILL) return RS_UDF;
    if (g_sig == SIGSEGV || g_sig == SIGBUS) return RS_FAULT;
    return RS_OTHER;
}

static const char *campo_dif(const hw_st *a, const hw_st *b, int sp_ok) {
    static char buf[64];
    for (int i = 0; i < 31; i++) {
        if (i == 18) continue;
        if (a->x[i] != b->x[i]) { snprintf(buf, sizeof buf, "x%d", i); return buf; }
    }
    if (!sp_ok && a->sp != b->sp) return "sp";
    if ((a->nzcv & 0xF0000000u) != (b->nzcv & 0xF0000000u)) return "nzcv";
    if ((a->fpcr & A64_FPCR_MASK) != (b->fpcr & A64_FPCR_MASK)) return "fpcr";
    if ((a->fpsr & 0x0800009Fu) != (b->fpsr & 0x0800009Fu)) return "fpsr";
    for (int i = 0; i < 32; i++)
        if (memcmp(&a->v[i], &b->v[i], 16)) { snprintf(buf, sizeof buf, "v%d", i); return buf; }
    return NULL;
}

typedef struct { unsigned long casos, batem, div, pulados, udf_ambos, hw_exec_nos_udf, nos_exec_hw_udf, fault_ambos, fault_dif; } placar_t;

static void mostra(const char *tipo, const grupo_t *g, uint32_t w, const hw_st *in, const hw_st *a, const hw_st *b, const char *cp) {
    printf("  %s %s %08x", tipo, g->nome, w);
    if (cp) {
        printf(" campo %s", cp);
        if (cp[0] == 'x') { int r = atoi(cp + 1); printf(" in=%016llx interp=%016llx hw=%016llx", (unsigned long long)in->x[r], (unsigned long long)a->x[r], (unsigned long long)b->x[r]); }
        else if (cp[0] == 'v') { int r = atoi(cp + 1); printf(" in=%016llx%016llx interp=%016llx%016llx hw=%016llx%016llx",
            (unsigned long long)in->v[r].d[1], (unsigned long long)in->v[r].d[0], (unsigned long long)a->v[r].d[1], (unsigned long long)a->v[r].d[0],
            (unsigned long long)b->v[r].d[1], (unsigned long long)b->v[r].d[0]); }
        else if (!strcmp(cp, "fpsr")) printf(" interp=%08llx hw=%08llx", (unsigned long long)a->fpsr, (unsigned long long)b->fpsr);
        else if (!strcmp(cp, "nzcv")) printf(" interp=%08llx hw=%08llx", (unsigned long long)a->nzcv, (unsigned long long)b->nzcv);
        printf(" fpcr=%08llx", (unsigned long long)in->fpcr);
    }
    printf("\n");
}

int main(int argc, char **argv) {
    unsigned long ncasos = 2000;
    unsigned exemplos = 5;
    int extras = 0;
    const char *sel[NGRUPOS];
    int nsel = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--casos") && i + 1 < argc) ncasos = strtoul(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--semente") && i + 1 < argc) rs = strtoull(argv[++i], NULL, 0) * 0x9E3779B97F4A7C15ull | 1;
        else if (!strcmp(argv[i], "--exemplos") && i + 1 < argc) exemplos = (unsigned)strtoul(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--extras")) extras = 1;
        else if (!strcmp(argv[i], "--listar")) { for (unsigned g = 0; g < NGRUPOS; g++) printf("%s\n", grupos[g].nome); return 0; }
        else if (nsel < (int)NGRUPOS) sel[nsel++] = argv[i];
    }
    g_code = mmap(NULL, CODE_SZ, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_PRIVATE | MAP_ANON | MAP_JIT, -1, 0);
    uint8_t *blk = mmap(NULL, MEM_MAP, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (g_code == MAP_FAILED || blk == MAP_FAILED) { perror("mmap"); return 2; }
    if (mprotect(blk + MEM_SZ, MEM_MAP - MEM_SZ, PROT_NONE)) { perror("mprotect"); return 2; }
    g_mem = blk;

    static char altstk[1 << 16];
    stack_t ss = { .ss_sp = altstk, .ss_size = sizeof altstk, .ss_flags = 0 };
    sigaltstack(&ss, NULL);
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_sig;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_NODEFER;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGILL, &sa, NULL);
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGTRAP, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL);

    static hw_st in, out_i, out_h;
    placar_t tot = {0};
    int falhou = 0;
    for (unsigned gi = 0; gi < NGRUPOS; gi++) {
        const grupo_t *g = &grupos[gi];
        if (nsel) {
            int ok = 0;
            for (int k = 0; k < nsel; k++) {
                size_t l = strlen(sel[k]);
                if (!strcmp(sel[k], g->nome) || (l && sel[k][l - 1] == '*' && !strncmp(sel[k], g->nome, l - 1))) ok = 1;
            }
            if (!ok) continue;
        }
        placar_t p = {0};
        unsigned mostrados = 0;
        for (unsigned long ci = 0; ci < ncasos; ci++) {
            estado(&in);
            uint32_t w = vicia(g, (uint32_t)rnd() & ~g->mask, &in) | g->val;
            w = (w & ~g->mask) | g->val;
            p.casos++;
            if (is_pac_1src(w) || is_pac_ls(w) || is_pacga(w)) { p.pulados++; continue; }
            if (is_unpred(w)) { p.pulados++; continue; }
            fill_mem(rnd());
            /* interpretador */
            pthread_jit_write_protect_np(0);
            build_page(&in, &out_h);
            g_code[SLOT / 4] = w;
            pthread_jit_write_protect_np(1);
            sys_icache_invalidate(g_code, CODE_SZ);
            memcpy(g_mem, g_mem0, MEM_SZ);
            int ri = run_interp(&in, &out_i, (a64_u64)(uintptr_t)g_code + SLOT);
            memcpy(g_mem_i, g_mem, MEM_SZ);
            int sp_mudou = ri == RS_OK && out_i.sp != in.sp;
            if (ri == RS_OTHER || sp_mudou) { p.pulados++; continue; }
            /* hardware */
            memcpy(g_mem, g_mem0, MEM_SZ);
            int rh = run_hw(&in, &out_h);
            if (ri == RS_UDF && rh == RS_UDF) { p.udf_ambos++; continue; }
            if (ri == RS_UDF) {                      /* o hardware executa (ou falha no acesso) algo que o mOS não anuncia */
                p.hw_exec_nos_udf++;
                if (extras && mostrados++ < exemplos) printf("  hw executa, nós UDF: %s %08x\n", g->nome, w);
                continue;
            }
            if (ri == RS_FAULT && rh == RS_FAULT) { p.fault_ambos++; continue; }
            if (ri == RS_OK && rh == RS_UDF) {
                p.nos_exec_hw_udf++;
                if (mostrados++ < exemplos) mostra("nós executamos, o hardware dá UDF:", g, w, &in, NULL, NULL, NULL);
                continue;
            }
            if (ri != rh) {
                p.fault_dif++;
                if (mostrados++ < exemplos) printf("  saída diferente %s %08x interp=%d hw=%d (sinal %d em %llx)\n", g->nome, w, ri, rh, g_sig, (unsigned long long)g_sig_addr);
                continue;
            }
            /* os dois executaram: estado e memória (sem os 16 bytes do epílogo em [sp-16, sp)) */
            const char *cp = campo_dif(&out_i, &out_h, 0);
            if (!cp) {
                a64_u64 slot = in.sp - 16 - (a64_u64)(uintptr_t)g_mem;
                for (unsigned k = 0; k < MEM_SZ; k++) {
                    if (k >= slot && k < slot + 16) continue;
                    if (g_mem[k] != g_mem_i[k]) { cp = "memória"; break; }
                }
            }
            if (!cp) p.batem++;
            else {
                p.div++;
                if (mostrados++ < exemplos) mostra("DIVERGE", g, w, &in, &out_i, &out_h, cp);
            }
        }
        printf("%-22s casos %6lu batem %6lu div %4lu | UDF nos dois %5lu, hw executa e nós UDF %5lu, nós executamos e hw UDF %3lu, "
               "falha nos dois %5lu, saída diferente %3lu, pulados %5lu\n",
               g->nome, p.casos, p.batem, p.div, p.udf_ambos, p.hw_exec_nos_udf, p.nos_exec_hw_udf, p.fault_ambos, p.fault_dif, p.pulados);
        fflush(stdout);
        tot.casos += p.casos; tot.batem += p.batem; tot.div += p.div; tot.udf_ambos += p.udf_ambos;
        tot.hw_exec_nos_udf += p.hw_exec_nos_udf; tot.nos_exec_hw_udf += p.nos_exec_hw_udf;
        tot.fault_ambos += p.fault_ambos; tot.fault_dif += p.fault_dif; tot.pulados += p.pulados;
        if (p.div || p.nos_exec_hw_udf || p.fault_dif) falhou = 1;
    }
    printf("TOTAL casos %lu batem %lu div %lu | UDF nos dois %lu, hw executa e nós UDF %lu, nós executamos e hw UDF %lu, "
           "falha nos dois %lu, saída diferente %lu, pulados %lu\n",
           tot.casos, tot.batem, tot.div, tot.udf_ambos, tot.hw_exec_nos_udf, tot.nos_exec_hw_udf, tot.fault_ambos, tot.fault_dif, tot.pulados);
    return falhou;
}
