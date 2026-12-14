/*
 * mOS — tradutor arm64 (frente JIT): emissão nativa de AdvSIMD/FP que é exata por construção
 * (operações de bits e inteiras, cópias, imediatos, moves entre registradores). Incluído por
 * jit_tr.c (usa o contexto T e os helpers de lá). FP aritmético (escalar e vetorial), comparações
 * e conversões só são nativos no caminho provadamente igual ao ARM (FPCR, flags do x86 e classe do
 * resultado conferidos em tempo de execução); o resto vai ao interpretador (primitivas a64_fp_*).
 * Recursos do host: SSE2 sempre; SSSE3/SSE4.1/SSE4.2 só se o CPUID disser (jit_g.*), senão
 * a instrução vai ao interpretador.
 * Convenção: xmm0..xmm5 são temporários; os registradores V ficam sempre em a64_cpu.
 */

#define VO(r) XM(RCPU, OFF_V(r))
#define VOE(r, off) XM(RCPU, OFF_V(r) + (int32_t)(off))
#define OFF_FPCR ((int32_t)offsetof(a64_cpu, fpcr))
#define OFF_FPSR ((int32_t)offsetof(a64_cpu, fpsr))
static int s_xtn(T *t, int q, int size, int n, int d);
static int s_uzptrn(T *t, int q, int size, int opc, int n, int m, int d);
static int s_fpvec(T *t, a64_u32 w);
static int s_addp(T *t, int q, int size, int n, int m, int d);
static int s_pmull64(T *t, int q, int n, int m, int d);
static int s_qaddsub(T *t, int q, int u, int size, int sub, int n, int m, int d);
static int s_qdmulh_h(T *t, int q, int rnd, int n, int m, int d);
static void s_lanecheck16(T *t, int q);
static void vcvtph2ps_r(T *t, int x, int s);
static void vcvtps2ph_r(T *t, int x, int s);
static int s_qxtn(T *t, int q, int u, int op, int size, int n, int d);
static int s_rshr(T *t, int x, int eb, int kind, int sh);
static int s_fcvt_vec_f(T *t, int q, int dbl, int u, int mode, int n, int d, int sc, int fbits);
static int s_addhn(T *t, int q, int u, int size, int sub, int n, int m, int d);
static int s_ldst_single(T *t, a64_u32 w);
static void s_round_packed(T *t, int pd, int dst, int src, int mode);
static void s_cvtsi_rax(T *t, int dbl, int uns);
static int s_shlreg(T *t, int q, int u, int size, int n, int m, int d, int scalar);
static int s_pairwise_mm(T *t, int q, int u, int size, int mn, int n, int m, int d);
static int s_rev(T *t, int q, int u, int op, int size, int n, int d);
static int s_cnt(T *t, int q, int n, int d);
static int s_iabs(T *t, int q, int size, int n, int d, int scalar);
static int s_scvtf(T *t, int q, int u, int size, int n, int d, int scalar);
static int s_frint_vec(T *t, int q, int size, int mode, int n, int d);
static int s_fabsneg_vec(T *t, int q, int size, int neg, int n, int d);
static int s_fminmax(T *t, int dbl, int which, int n, int m, int d);
static int s_frint_sc(T *t, int dbl, int opc, int n, int d);
static int s_fcvt_gpr(T *t, int dbl, int sf, int rmode, int opc, int n, int d, int fbits);
static int s_shift_scalar(T *t, a64_u32 w);
static int s_shimm(T *t, int x, int eb, int kind, int sh);
static int s_fcmpv(T *t, int q, int dbl, int kind, int abs, int n, int m, int d, int sc);
static int s_fcvtz_vec(T *t, int q, int dbl, int u, int n, int d, int sc);
static int s_fcvt_vec(T *t, int q, int dbl, int u, int mode, int n, int d, int sc);
static int s_fpsc_elem(T *t, int kind, int dbl, int n, int m, int lane, int d);
static int s_faddp_lo(T *t, int dbl, int sc, int n, int m, int d);
static void s_lanecheck(T *t, int dbl, int q);
static int s_fcmp16(T *t, int q, int kind, int abs, int n, int m, int d);
static int s_fmaxmin16(T *t, int q, int mn, int n, int m, int d);
static void s_wsc_rax(T *t, int d);
static void s_widen(T *t, int x, int v, int hi, int sz, int sgn);
static int s_dot(T *t, int q, int sa, int sb, int n, int m, int lane, int d);
static void s_qaddsub_core(T *t, int u, int size, int sub);
static int s_qdmulh_s(T *t, int q, int rnd, int n, int m, int lane, int d);
static int s_sqdmull(T *t, int q, int size, int acc, int n, int m, int lane, int d);
static void s_replicate(T *t, int size);
static int s_qaddsub_sc(T *t, int u, int size, int sub, int n, int m, int d);
static int s_sqabsneg(T *t, int q, int size, int neg, int n, int d, int sc);
static int s_scalar_simd(T *t, a64_u32 w);

static void s_ld(T *t, int x, int v) { x_movdqu_ld(B, x, VO(v)); }
static void s_st(T *t, int v, int x, int q) {
    if (!q) xop2(B, XF_F3, 0x7E, x, XR(x));        /* movq x, x: zera 127:64 */
    x_movdqu_st(B, VO(v), x);
}
static void s_op(T *t, unsigned op, int x, int y) { xop2(B, XF_66, op, x, XR(y)); }
static void s_op38(T *t, unsigned op, int x, int y) { xop3(B, XF_66, 0x38, op, x, XR(y)); }
static void s_shiftdq(T *t, int x, int left, int bytes) { if (bytes) { xop2(B, XF_66, 0x73, left ? 7 : 3, XR(x)); xe8(B, (a64_u8)bytes); } }
static void s_ones(T *t, int x) { s_op(t, 0x76, x, x); }                 /* pcmpeqd x, x */
static void s_zero(T *t, int x) { s_op(t, 0xEF, x, x); }                 /* pxor x, x */
static void s_const(T *t, int x, a64_u64 pat) {                         /* x = pat:pat */
    x_mov_ri(B, XAX, pat);
    xop2(B, XF_66 | XF_W, 0x6E, x, XR(XAX));        /* movq x, rax */
    s_op(t, 0x6C, x, x);                            /* punpcklqdq */
}
/* escreve um escalar de 'eb' bits (em rax, já zero-estendido) em V[d] zerando o resto */
static void s_wsc_rax(T *t, int d) {
    x_mov_mr(B, 1, VO(d), XAX);
    x_mov_mi(B, 1, VOE(d, 8), 0);
}
static void s_vstore64(T *t, int d, int q) {        /* V[d] = rax : (q ? rax : 0) */
    x_mov_mr(B, 1, VO(d), XAX);
    if (q) x_mov_mr(B, 1, VOE(d, 8), XAX); else x_mov_mi(B, 1, VOE(d, 8), 0);
}
/* elemento de V[v] (índice idx, tamanho 1<<size bytes) em rax, zero-estendido */
static void s_elem(T *t, int v, int idx, int size) {
    xo m = VOE(v, idx << size);
    if (size == 0) x_movzx8(B, XAX, m);
    else if (size == 1) x_movzx16(B, XAX, m);
    else x_mov_rm(B, size == 3, XAX, m);
}
static void s_replicate(T *t, int size) {           /* rax (zero-estendido) → padrão de 64 bits */
    if (size == 0) { x_mov_ri(B, XCX, 0x0101010101010101ull); x_imul_rr(B, 1, XAX, XR(XCX)); }
    else if (size == 1) { x_mov_ri(B, XCX, 0x0001000100010001ull); x_imul_rr(B, 1, XAX, XR(XCX)); }
    else if (size == 2) { x_mov_rr(B, 1, XCX, XAX); x_shift_ri(B, 1, S_SHL, XCX, 32); x_alu_rr(B, 1, A_OR, XAX, XCX); }
}

/* comparação inteira por lanes: x = (x OP y) com OP = gt (signed) / eq; usa SSE4.x para 64 bits */
static int s_cmp(T *t, int eq, int size, int x, int y) {
    if (size == 3) {
        if (eq) { if (!jit_g.sse41) return 0; s_op38(t, 0x29, x, y); }
        else { if (!jit_g.sse42) return 0; s_op38(t, 0x37, x, y); }
        return 1;
    }
    s_op(t, (eq ? 0x74 : 0x64) + (unsigned)size, x, y);
    return 1;
}
static const a64_u64 s_signbits[4] = { 0x8080808080808080ull, 0x8000800080008000ull, 0x8000000080000000ull, 0x8000000000000000ull };

/* x = max/min(x, y) por lane de 8/16/32 bits (u = sem sinal). 0 se o host não tem a instrução. */
static int s_maxmin(T *t, int x, int y, int u, int mn, int size) {
    static const unsigned sse2op[3][4] = { { 0, 0xDE, 0, 0xDA }, { 0xEE, 0, 0xEA, 0 }, { 0, 0, 0, 0 } };
    static const unsigned sse4op[3][4] = { { 0x3C, 0, 0x38, 0 }, { 0, 0x3E, 0, 0x3A }, { 0x3D, 0x3F, 0x39, 0x3B } };
    int k = mn * 2 + u;
    if (size > 2) return 0;
    if (sse2op[size][k]) s_op(t, sse2op[size][k], x, y);
    else { if (!jit_g.sse41) return 0; s_op38(t, sse4op[size][k], x, y); }
    return 1;
}
/* xmm0 = op(xmm0, xmm1) das metades: kind 0 HADD, 1 RHADD, 2 HSUB, sem sinal; com sinal, as
 * entradas viram sem sinal com o bit de cima invertido (o viés some no HSUB e volta no resto).
 * Identidades: hadd = (a & b) + ((a ^ b) >> 1), rhadd = (a | b) - ((a ^ b) >> 1),
 * hsub = ((a ^ b) >> 1) - (~a & b). Usa xmm2..xmm4. */
static void s_halving(T *t, int kind, int u, int size) {
    int eb = 8 << size;
    if (!u) { s_const(t, 2, s_signbits[size]); s_op(t, 0xEF, 0, 2); s_op(t, 0xEF, 1, 2); }
    x_movdqa_ld(B, 3, XR(0));
    s_op(t, 0xEF, 3, 1);                            /* a ^ b */
    s_shimm(t, 3, eb, 1, 1);                        /* (a ^ b) >> 1 */
    static const unsigned add[3] = { 0xFC, 0xFD, 0xFE }, sub[3] = { 0xF8, 0xF9, 0xFA };
    if (kind == 0) { s_op(t, 0xDB, 0, 1); s_op(t, add[size], 0, 3); }
    else if (kind == 1) { s_op(t, 0xEB, 0, 1); s_op(t, sub[size], 0, 3); }
    else { xop2(B, XF_66, 0xDF, 0, XR(1)); s_op(t, sub[size], 3, 0); x_movdqa_ld(B, 0, XR(3)); }
    if (!u && kind != 2) s_op(t, 0xEF, 0, 2);
}
/* MUL de bytes: pares e ímpares com pmullw. xmm0 = xmm0 * xmm1. Usa xmm2..xmm4. */
static void s_mul8(T *t) {
    x_movdqa_ld(B, 2, XR(0));
    x_movdqa_ld(B, 3, XR(1));
    s_op(t, 0xD5, 0, 1);                            /* pares: byte baixo de cada palavra */
    s_const(t, 4, 0x00FF00FF00FF00FFull);
    s_op(t, 0xDB, 0, 4);
    xop2(B, XF_66, 0x71, 2, XR(2)); xe8(B, 8);      /* psrlw 8 */
    xop2(B, XF_66, 0x71, 2, XR(3)); xe8(B, 8);
    s_op(t, 0xD5, 2, 3);
    xop2(B, XF_66, 0x71, 6, XR(2)); xe8(B, 8);      /* psllw 8 */
    s_op(t, 0xEB, 0, 2);
}

static int s_three_same_x(T *t, a64_u32 w, int sc);
static int s_three_same(T *t, a64_u32 w) { return s_three_same_x(t, w, 0); }
/* sc: forma escalar D (q = 0, size = 3 aceito) */
static int s_three_same_x(T *t, a64_u32 w, int sc) {
    int q = (int)BIT(w, 30), u = (int)BIT(w, 29), size = (int)BITS(w, 23, 22), op = (int)BITS(w, 15, 11);
    if (op >= 0x18) return s_fpvec(t, w);           /* FP vetorial */
    int m = (int)BITS(w, 20, 16), n = (int)BITS(w, 9, 5), d = (int)(w & 31);
    if (op == 0x03) {
        s_ld(t, 0, n);
        s_ld(t, 1, m);
        int r = 0;
        switch ((u << 2) | size) {
        case 0: s_op(t, 0xDB, 0, 1); break;
        case 1: s_op(t, 0xDF, 1, 0); r = 1; break;                      /* pandn: ~m & n */
        case 2: s_op(t, 0xEB, 0, 1); break;
        case 3: s_ones(t, 2); s_op(t, 0xEF, 1, 2); s_op(t, 0xEB, 0, 1); break;
        case 4: s_op(t, 0xEF, 0, 1); break;
        case 5: s_ld(t, 2, d); s_op(t, 0xEF, 0, 1); s_op(t, 0xDB, 0, 2); s_op(t, 0xEF, 0, 1); break;   /* BSL */
        case 6: s_ld(t, 2, d); s_op(t, 0xEF, 0, 2); s_op(t, 0xDB, 0, 1); s_op(t, 0xEF, 0, 2); break;   /* BIT */
        default: s_ld(t, 2, d); s_op(t, 0xEF, 0, 2); s_op(t, 0xDF, 1, 0); s_op(t, 0xEF, 1, 2); r = 1; break; /* BIF */
        }
        s_st(t, d, r, q);
        return 1;
    }
    if (size == 3 && !q && !sc) return 0;
    switch (op) {
    case 0x00: case 0x02: case 0x04:                /* SHADD UHADD / SRHADD URHADD / SHSUB UHSUB */
        if (size == 3) return 0;
        s_ld(t, 0, n); s_ld(t, 1, m);
        s_halving(t, op >> 1, u, size);
        s_st(t, d, 0, q);
        return 1;
    case 0x0E: case 0x0F:                           /* SABD UABD / SABA UABA: max - min */
        if (size == 3 || (size != 0 && !jit_g.sse41) || (size == 0 && !u && !jit_g.sse41)) return 0;
        s_ld(t, 0, n); s_ld(t, 1, m);
        x_movdqa_ld(B, 2, XR(0));
        s_maxmin(t, 0, 1, u, 0, size);
        s_maxmin(t, 1, 2, u, 1, size);
        s_op(t, 0xF8 + (unsigned)size, 0, 1);
        if (op == 0x0F) { s_ld(t, 1, d); s_op(t, 0xFC + (unsigned)size, 0, 1); }
        s_st(t, d, 0, q);
        return 1;
    case 0x12:                                      /* MLA / MLS */
        if (size == 3 || (size == 2 && !jit_g.sse41)) return 0;
        s_ld(t, 0, n); s_ld(t, 1, m);
        if (size == 0) s_mul8(t); else if (size == 1) s_op(t, 0xD5, 0, 1); else s_op38(t, 0x40, 0, 1);
        s_ld(t, 1, d);
        if (u) { s_op(t, 0xF8 + (unsigned)size, 1, 0); s_st(t, d, 1, q); }
        else { s_op(t, 0xFC + (unsigned)size, 0, 1); s_st(t, d, 0, q); }
        return 1;
    case 0x10:                                      /* ADD / SUB */
        s_ld(t, 0, n); s_ld(t, 1, m);
        if (size == 3) s_op(t, u ? 0xFB : 0xD4, 0, 1);
        else s_op(t, (u ? 0xF8 : 0xFC) + (unsigned)size, 0, 1);
        s_st(t, d, 0, q);
        return 1;
    case 0x11:                                      /* CMTST / CMEQ */
        if (size == 3 && !jit_g.sse41) return 0;
        s_ld(t, 0, n); s_ld(t, 1, m);
        if (u) s_cmp(t, 1, size, 0, 1);
        else { s_op(t, 0xDB, 0, 1); s_zero(t, 1); s_cmp(t, 1, size, 0, 1); s_ones(t, 1); s_op(t, 0xEF, 0, 1); }
        s_st(t, d, 0, q);
        return 1;
    case 0x06: case 0x07: {                         /* CMGT CMHI / CMGE CMHS */
        if (size == 3 && !jit_g.sse42) return 0;
        int ge = op == 0x07;
        s_ld(t, 0, n); s_ld(t, 1, m);
        if (u) { s_const(t, 2, s_signbits[size]); s_op(t, 0xEF, 0, 2); s_op(t, 0xEF, 1, 2); }
        int r = 0;
        if (!ge) s_cmp(t, 0, size, 0, 1);
        else { s_cmp(t, 0, size, 1, 0); s_ones(t, 2); s_op(t, 0xEF, 1, 2); r = 1; }      /* !(m > n) */
        s_st(t, d, r, q);
        return 1;
    }
    case 0x0C: case 0x0D: {                         /* SMAX UMAX / SMIN UMIN */
        if (size == 3) return 0;
        int mn = op == 0x0D;
        static const unsigned sse2op[3][4] = { { 0, 0xDE, 0, 0xDA }, { 0xEE, 0, 0xEA, 0 }, { 0, 0, 0, 0 } };
        static const unsigned sse4op[3][4] = { { 0x3C, 0, 0x38, 0 }, { 0, 0x3E, 0, 0x3A }, { 0x3D, 0x3F, 0x39, 0x3B } };
        int k = mn * 2 + u;
        s_ld(t, 0, n); s_ld(t, 1, m);
        if (sse2op[size][k]) s_op(t, sse2op[size][k], 0, 1);
        else { if (!jit_g.sse41) return 0; s_op38(t, sse4op[size][k], 0, 1); }
        s_st(t, d, 0, q);
        return 1;
    }
    case 0x16:                                      /* SQDMULH / SQRDMULH */
        return size == 1 ? s_qdmulh_h(t, q, u, n, m, d) : size == 2 ? s_qdmulh_s(t, q, u, n, m, -1, d) : 0;
    case 0x01: case 0x05:                           /* SQADD UQADD / SQSUB UQSUB */
        return s_qaddsub(t, q, u, size, op == 0x05, n, m, d);
    case 0x17:                                      /* ADDP */
        if (u) return 0;
        return s_addp(t, q, size, n, m, d);
    case 0x13:                                      /* MUL (PMUL fica com o interpretador) */
        if (u || size == 3 || (size == 2 && !jit_g.sse41)) return 0;
        s_ld(t, 0, n); s_ld(t, 1, m);
        if (size == 0) s_mul8(t); else if (size == 1) s_op(t, 0xD5, 0, 1); else s_op38(t, 0x40, 0, 1);
        s_st(t, d, 0, q);
        return 1;
    case 0x08:                                      /* SSHL / USHL */
        return s_shlreg(t, q, u, size, n, m, d, 0);
    case 0x14: case 0x15:                           /* SMAXP UMAXP / SMINP UMINP */
        if (size == 3) return 0;
        return s_pairwise_mm(t, q, u, size, op == 0x15, n, m, d);
    }
    return 0;
}

static int s_misc_x(T *t, a64_u32 w, int sc);
static int s_addlp(T *t, int q, int u, int size, int acc, int n, int d);
static int s_clz(T *t, int q, int size, int cls, int n, int d);
static void s_pshufb(T *t, int x, int mask);
static void s_const2(T *t, int x, a64_u64 lo, a64_u64 hi);
static int s_fcvtln(T *t, int narrow, int q, int sz, int n, int d);
static void mx_clean(T *t);
static void ixc_if_pe(T *t);
static int s_frint_vec_x(T *t, int q, int size, int mode, int n, int d, int ixc);
static int fpv_core(T *t, unsigned x86, int fma, int dbl, int q, int d, int n, int m, int lane);
static int s_misc(T *t, a64_u32 w) { return s_misc_x(t, w, 0); }
/* SADDLP / UADDLP / SADALP / UADALP: soma de pares vizinhos alargada (acc: + V[d]) */
static int s_addlp(T *t, int q, int u, int size, int acc, int n, int d) {
    if (size == 3 || !jit_g.ssse3 || (size == 2 && !jit_g.sse41)) return 0;
    if (q) s_ld(t, 0, n); else x_movq_ld(B, 0, VO(n));
    if (size == 0) {                                /* pmaddubsw: 1º operando sem sinal, 2º com sinal */
        s_const(t, 1, 0x0101010101010101ull);
        if (u) s_op38(t, 0x04, 0, 1);
        else { s_op38(t, 0x04, 1, 0); x_movdqa_ld(B, 0, XR(1)); }
    } else if (size == 1) {
        if (!u) { s_const(t, 1, 0x0001000100010001ull); s_op(t, 0xF5, 0, 1); }   /* pmaddwd */
        else {
            x_movdqa_ld(B, 1, XR(0));
            xop2(B, XF_66, 0x72, 2, XR(1)); xe8(B, 16);     /* psrld 16 */
            s_const(t, 2, 0x0000FFFF0000FFFFull); s_op(t, 0xDB, 0, 2);
            s_op(t, 0xFE, 0, 1);
        }
    } else {
        xop2(B, XF_66, 0x70, 1, XR(0)); xe8(B, 0xDD);       /* ímpares */
        xop2(B, XF_66, 0x70, 0, XR(0)); xe8(B, 0x88);       /* pares */
        s_op38(t, u ? 0x35 : 0x25, 0, 0); s_op38(t, u ? 0x35 : 0x25, 1, 1);
        s_op(t, 0xD4, 0, 1);
    }
    if (acc) { static const unsigned padd[3] = { 0xFD, 0xFE, 0xD4 }; s_ld(t, 1, d); s_op(t, padd[size], 0, 1); }
    s_st(t, d, 0, q);
    return 1;
}
/* FCVTL/FCVTL2 (H→S, S→D) e FCVTN/FCVTN2 (S→H, D→S). Alargar é exato; estreitar arredonda em
 * RN (o MXCSR limpo). NaN, FPCR fora do padrão (RMode, FZ, FZ16, DN, AHP) e exceções além de PE vão
 * ao interpretador antes de gravar. */
static int s_fcvtln(T *t, int narrow, int q, int sz, int n, int d) {
    if (!sz && !jit_g.f16c) return 0;
    fl_clobber(t);
    mx_clean(t);
    x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 0x07C80000);
    slow_if(t, CC_NE);
    int src_d = narrow && sz;                       /* entrada em D? */
    if (!narrow) {
        x_movq_ld(B, 0, q ? VOE(n, 8) : VO(n));
        if (!sz) vcvtph2ps_r(t, 0, 0);
        x_movdqa_ld(B, 1, XR(0));
        xop2(B, 0, 0xC2, 1, XR(0)); xe8(B, 3);      /* NaN (em f32: o alargamento de H é exato) */
        xop2(B, XF_66, 0xD7, XAX, XR(1));
        x_test_ri(B, 0, XR(XAX), sz ? 0xFF : 0xFFFF);
        slow_if(t, CC_NE);
        if (sz) xop2(B, 0, 0x5A, 0, XR(0));         /* cvtps2pd */
    } else {
        s_ld(t, 0, n);
        x_movdqa_ld(B, 1, XR(0));
        xop2(B, src_d ? XF_66 : 0, 0xC2, 1, XR(0)); xe8(B, 3);
        xop2(B, XF_66, 0xD7, XAX, XR(1));
        x_test_rr(B, 0, XAX, XAX);
        slow_if(t, CC_NE);
        if (sz) xop2(B, XF_66, 0x5A, 0, XR(0));     /* cvtpd2ps */
        else { x_movdqa_ld(B, 1, XR(0)); vcvtps2ph_r(t, 0, 1); }   /* imediato 0: RN */
    }
    xop2(B, 0, 0xAE, 3, XM(XSP, 0));
    x_test8_mi(B, XM(XSP, 0), 0x1F);
    slow_if(t, CC_NE);
    ixc_if_pe(t);
    t->mxclean = 0;
    if (!narrow) s_st(t, d, 0, 1);
    else if (q) x_movq_st(B, VOE(d, 8), 0);
    else s_st(t, d, 0, 0);
    return 1;
}
/* CLZ / CLS vetoriais de 8, 16 e 32 bits. Bytes: tabela de nibbles com pshufb (clz8 = clz(alto) ou
 * 4 + clz(baixo)); 16 e 32 bits juntam as metades (alto + (alto == largura ? baixo : 0)).
 * CLS(x) = CLZ(x ^ (x >> (e - 1))) - 1. Usa xmm0..xmm4. */
static int s_clz(T *t, int q, int size, int cls, int n, int d) {
    if (size == 3 || !jit_g.ssse3) return 0;
    int eb = 8 << size;
    if (q) s_ld(t, 0, n); else x_movq_ld(B, 0, VO(n));
    if (cls) { x_movdqa_ld(B, 1, XR(0)); s_shimm(t, 1, eb, 2, eb - 1); s_op(t, 0xEF, 0, 1); }
    s_const2(t, 4, 0x0101010102020304ull, 0);      /* clz de 0..15 em 4 bits */
    x_movdqa_ld(B, 1, XR(0));
    xop2(B, XF_66, 0x71, 2, XR(1)); xe8(B, 4);      /* psrlw 4 */
    s_const(t, 2, 0x0F0F0F0F0F0F0F0Full);
    s_op(t, 0xDB, 1, 2);                            /* nibble alto */
    s_op(t, 0xDB, 0, 2);                            /* nibble baixo */
    x_movdqa_ld(B, 3, XR(4)); s_pshufb(t, 3, 1);    /* clz(alto) */
    s_pshufb(t, 4, 0);                              /* clz(baixo) */
    s_zero(t, 2); s_op(t, 0x74, 1, 2);              /* alto == 0 */
    s_op(t, 0xDB, 4, 1);
    s_op(t, 0xFC, 3, 4);                            /* xmm3 = clz por byte */
    for (int w = 16; w <= eb; w <<= 1) {            /* junta pares: largura w a partir de w/2 */
        int h = w / 2;
        x_movdqa_ld(B, 0, XR(3));
        s_shimm(t, 0, w, 1, h);                     /* contagem da metade alta */
        s_const(t, 2, w == 16 ? 0x00FF00FF00FF00FFull : 0x0000FFFF0000FFFFull);
        s_op(t, 0xDB, 3, 2);                        /* da metade baixa */
        s_const(t, 2, w == 16 ? 0x0008000800080008ull : 0x0000001000000010ull);
        s_op(t, w == 16 ? 0x75 : 0x76, 2, 0);       /* alta == h */
        s_op(t, 0xDB, 3, 2);
        s_op(t, w == 16 ? 0xFD : 0xFE, 3, 0);
    }
    if (cls) { s_const(t, 2, size == 0 ? 0x0101010101010101ull : size == 1 ? 0x0001000100010001ull : 0x0000000100000001ull);
               s_op(t, 0xF8 + (unsigned)size, 3, 2); }
    s_st(t, d, 3, q);
    return 1;
}
static int s_misc_x(T *t, a64_u32 w, int sc) {
    int q = (int)BIT(w, 30), u = (int)BIT(w, 29), size = (int)BITS(w, 23, 22), op = (int)BITS(w, 16, 12);
    int n = (int)BITS(w, 9, 5), d = (int)(w & 31);
    if (op == 0x00 || (op == 0x01 && !u)) return s_rev(t, q, u, op, size, n, d);
    if (op == 0x05 && !u && size == 0) return s_cnt(t, q, n, d);
    if (op == 0x0B && !u) return s_iabs(t, q, size, n, d, 0);
    if (op == 0x1D && !(size & 2)) return s_scvtf(t, q, u, size, n, d, 0);
    {
        int key = (u << 6) | ((size >> 1) << 5) | op;
        if (key == 0x58) return s_frint_vec(t, q, size, 4, n, d);   /* FRINTA */
        if (key == 0x1E || key == 0x5E || key == 0x1F || key == 0x5F) {   /* FRINT32Z/X FRINT64Z/X */
            return s_frint_vec_x(t, q, size, (key & 0x40) ? -1 : 3, n, d, ((key & 1) ? 64 : 32) << 8 | 1);   /* os quatro levantam IXC */
        }
        if (key == 0x59) return s_frint_vec_x(t, q, size, -1, n, d, 1);   /* FRINTX */
        if (key == 0x7F && !(size == 3 && !q)) return fpv_core(t, 0x51, 0, size & 1, q, d, n, n, -1);   /* FSQRT */
        if (key == 0x18 || key == 0x19 || key == 0x38 || key == 0x39 || key == 0x79)
            return s_frint_vec(t, q, size, key == 0x79 ? -1 : key == 0x18 ? 0 : key == 0x19 ? 1 : key == 0x38 ? 2 : 3, n, d);
        if (key == 0x2F || key == 0x6F) return s_fabsneg_vec(t, q, size, key == 0x6F, n, d);
        if (!((size & 1) && !q && !sc)) {           /* FCVT{N,P,M,Z,A}{S,U}; D com Q = 0 é reservado */
            int k = key & 0x3F, mode = k == 0x1A ? 0 : k == 0x3A ? 1 : k == 0x1B ? 2 : k == 0x3B ? 3 : k == 0x1C ? 4 : -1;
            if (mode >= 0) return s_fcvt_vec(t, q, size & 1, u, mode, n, d, sc);
        }
        if ((key == 0x2C || key == 0x6C || key == 0x2D || key == 0x6D || key == 0x2E) && !(size == 3 && !q && !sc)) {
            int kind = key == 0x2D ? 0 : key == 0x6C ? -1 : key == 0x2C ? -2 : key == 0x6D ? 3 : 4;
            if (kind < 0) {                         /* FCMGE/FCMGT #0: 0 <= n, 0 < n como m = 0 */
                /* n >= 0 ⇔ 0 <= n: o núcleo compara m(=0) com n */
                return s_fcmpv(t, q, size & 1, kind == -1 ? 1 : 2, 0, n, 32, d, sc);
            }
            return s_fcmpv(t, q, size & 1, kind, 0, n, 32, d, sc);
        }
    }
    if (op == 0x05 && u && size == 1 && jit_g.ssse3) {   /* RBIT: nibbles invertidos por tabela */
        if (q) s_ld(t, 0, n); else x_movq_ld(B, 0, VO(n));
        s_const2(t, 4, 0x0E060A020C040800ull, 0x0F070B030D050901ull);
        x_movdqa_ld(B, 1, XR(0));
        xop2(B, XF_66, 0x71, 2, XR(1)); xe8(B, 4);  /* psrlw 4 */
        s_const(t, 2, 0x0F0F0F0F0F0F0F0Full);
        s_op(t, 0xDB, 1, 2); s_op(t, 0xDB, 0, 2);   /* alto, baixo */
        x_movdqa_ld(B, 3, XR(4)); s_pshufb(t, 3, 0); /* rev(baixo) */
        s_pshufb(t, 4, 1);                          /* rev(alto) */
        xop2(B, XF_66, 0x71, 6, XR(3)); xe8(B, 4);  /* rev(baixo) << 4 (sem vazar: rev < 16) */
        s_op(t, 0xEB, 3, 4);
        s_st(t, d, 3, q);
        return 1;
    }
    if (op == 0x05 && u && size == 0) {             /* NOT */
        s_ld(t, 0, n); s_ones(t, 1); s_op(t, 0xEF, 0, 1); s_st(t, d, 0, q);
        return 1;
    }
    if (size == 3 && !q && !sc) return 0;
    switch (op) {
    case 0x08: case 0x09: case 0x0A: {              /* CMGT/CMGE/CMEQ/CMLE/CMLT #0 */
        if (op == 0x0A && u) return 0;
        if (size == 3 && !(op == 0x09 && !u ? jit_g.sse41 : jit_g.sse42)) return 0;
        s_ld(t, 0, n); s_zero(t, 1);
        int r = 0;
        if (op == 0x08 && !u) s_cmp(t, 0, size, 0, 1);                                 /* n > 0 */
        else if (op == 0x08) { s_cmp(t, 0, size, 1, 0); s_ones(t, 2); s_op(t, 0xEF, 1, 2); r = 1; }  /* !(0 > n) */
        else if (!u && op == 0x09) s_cmp(t, 1, size, 0, 1);                            /* n == 0 */
        else if (op == 0x09) { s_cmp(t, 0, size, 0, 1); s_ones(t, 2); s_op(t, 0xEF, 0, 2); } /* !(n > 0) */
        else { s_cmp(t, 0, size, 1, 0); r = 1; }                                        /* 0 > n */
        s_st(t, d, r, q);
        return 1;
    }
    case 0x14:                                      /* SQXTN UQXTN */
        return s_qxtn(t, q, u, 0x14, size, n, d);
    case 0x12:                                      /* XTN / XTN2, SQXTUN */
        if (u) return s_qxtn(t, q, u, 0x12, size, n, d);
        return s_xtn(t, q, size, n, d);
    case 0x04:                                      /* CLS / CLZ */
        if (sc) return 0;
        return s_clz(t, q, size, !u, n, d);
    case 0x13:                                      /* SHLL / SHLL2: alarga e desloca pela largura */
        if (!u || sc || size == 3) return 0;
        s_widen(t, 0, n, q, size, 0);
        s_shimm(t, 0, 16 << size, 0, 8 << size);
        s_st(t, d, 0, 1);
        return 1;
    case 0x16: case 0x17:                           /* FCVTN FCVTN2 / FCVTL FCVTL2 (size 0x) */
        if (u || sc || (size & 2)) return 0;
        return s_fcvtln(t, op == 0x16, q, size & 1, n, d);
    case 0x02: case 0x06:                           /* SADDLP UADDLP / SADALP UADALP */
        if (sc) return 0;
        return s_addlp(t, q, u, size, op == 0x06, n, d);
    case 0x07:                                      /* SQABS / SQNEG */
        return s_sqabsneg(t, q, size, u, n, d, sc);
    case 0x0B:                                      /* NEG (ABS vai ao interpretador) */
        if (!u) return 0;
        s_ld(t, 1, n); s_zero(t, 0);
        if (size == 3) s_op(t, 0xFB, 0, 1); else s_op(t, 0xF8 + (unsigned)size, 0, 1);
        s_st(t, d, 0, q);
        return 1;
    }
    return 0;
}

static int s_across(T *t, a64_u32 w) {
    int q = (int)BIT(w, 30), u = (int)BIT(w, 29), size = (int)BITS(w, 23, 22), op = (int)BITS(w, 16, 12);
    int n = (int)BITS(w, 9, 5), d = (int)(w & 31);
    if (size == 3 || (size == 2 && !q)) return 0;
    if (op == 0x1B && !u && size == 0) {            /* ADDV B */
        s_ld(t, 0, n);
        if (!q) xop2(B, XF_F3, 0x7E, 0, XR(0));
        s_zero(t, 1);
        s_op(t, 0xF6, 0, 1);                        /* psadbw */
        x_movdqa_ld(B, 1, XR(0));
        s_shiftdq(t, 1, 0, 8);
        s_op(t, 0xD4, 0, 1);
        x_movd_st(B, XR(XAX), 0);
        x_movzx8(B, XAX, XR(XAX));
        s_wsc_rax(t, d);
        return 1;
    }
    static const unsigned padd[4] = { 0xFC, 0xFD, 0xFE, 0xD4 };
    if (op == 0x1B && !u) {                         /* ADDV H/S: somas com volta, metade a metade */
        s_ld(t, 0, n);
        for (int sh = q ? 8 : 4; sh >= (1 << size); sh >>= 1) {
            x_movdqa_ld(B, 1, XR(0)); s_shiftdq(t, 1, 0, sh); s_op(t, padd[size], 0, 1);
        }
        x_movd_st(B, XR(XAX), 0);
        if (size == 1) x_movzx16(B, XAX, XR(XAX));
        s_wsc_rax(t, d);
        return 1;
    }
    if (u && (op == 0x0C || op == 0x0F) && !(size & 1) && q) {   /* FMAXNMV FMINNMV FMAXV FMINV de 4S */
        int mn = size >> 1;
        fl_clobber(t);
        x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 1u << 24);
        slow_if(t, CC_NE);
        s_ld(t, 0, n);
        x_movdqa_ld(B, 1, XR(0));
        xop2(B, 0, 0xC2, 1, XR(0)); xe8(B, 3);      /* NaN em alguma lane */
        xop2(B, XF_66, 0xD7, XAX, XR(1));
        x_test_rr(B, 0, XAX, XAX);
        slow_if(t, CC_NE);
        for (int k = 0; k < 2; k++) {               /* (a0 op a1) op (a2 op a3), zeros na ordem do ARM */
            xop2(B, XF_66, 0x70, 1, XR(0)); xe8(B, k ? 0xB1 : 0x4E);
            x_movdqa_ld(B, 2, XR(0)); xop2(B, 0, 0xC2, 2, XR(1)); xe8(B, 0);
            x_movdqa_ld(B, 3, XR(0)); xop2(B, 0, mn ? 0x56 : 0x54, 3, XR(1));
            xop2(B, 0, mn ? 0x5D : 0x5F, 0, XR(1));
            s_op(t, 0xDB, 3, 2);
            xop2(B, XF_66, 0xDF, 2, XR(0));
            s_op(t, 0xEB, 2, 3);
            x_movdqa_ld(B, 0, XR(2));
        }
        t->mxclean = 0;
        x_movd_st(B, XR(XAX), 0);
        s_wsc_rax(t, d);
        return 1;
    }
    if (op == 0x03) {                               /* SADDLV / UADDLV: alarga e soma (sem estouro) */
        if (!jit_g.sse41) return 0;
        static const unsigned wid[2][3] = { { 0x20, 0x23, 0x25 }, { 0x30, 0x33, 0x35 } };   /* pmovsx / pmovzx */
        s_ld(t, 2, n);
        s_op38(t, wid[u][size], 0, 2);
        if (q) { s_shiftdq(t, 2, 0, 8); s_op38(t, wid[u][size], 1, 2); s_op(t, padd[size + 1], 0, 1); }
        for (int sh = 8; sh >= (2 << size); sh >>= 1) {
            x_movdqa_ld(B, 1, XR(0)); s_shiftdq(t, 1, 0, sh); s_op(t, padd[size + 1], 0, 1);
        }
        if (size == 2) xop2(B, XF_66 | XF_W, 0x7E, 0, XR(XAX));   /* movq rax, xmm0 */
        else { x_movd_st(B, XR(XAX), 0); if (size == 0) x_movzx16(B, XAX, XR(XAX)); }
        s_wsc_rax(t, d);
        return 1;
    }
    if (op != 0x0A && op != 0x1A) return 0;         /* MAXV / MINV */
    int mn = op == 0x1A, k = mn * 2 + u;
    static const unsigned sse2op[3][4] = { { 0, 0xDE, 0, 0xDA }, { 0xEE, 0, 0xEA, 0 }, { 0, 0, 0, 0 } };
    static const unsigned sse4op[3][4] = { { 0x3C, 0, 0x38, 0 }, { 0, 0x3E, 0, 0x3A }, { 0x3D, 0x3F, 0x39, 0x3B } };
    if (!sse2op[size][k] && !jit_g.sse41) return 0;
    s_ld(t, 0, n);
    for (int sh = q ? 8 : 4; sh >= (1 << size); sh >>= 1) {
        x_movdqa_ld(B, 1, XR(0));
        s_shiftdq(t, 1, 0, sh);
        if (sse2op[size][k]) s_op(t, sse2op[size][k], 0, 1); else s_op38(t, sse4op[size][k], 0, 1);
    }
    x_movd_st(B, XR(XAX), 0);
    if (size == 0) x_movzx8(B, XAX, XR(XAX));
    else if (size == 1) x_movzx16(B, XAX, XR(XAX));
    s_wsc_rax(t, d);
    return 1;
}

static int s_copy(T *t, a64_u32 w) {
    int q = (int)BIT(w, 30), op = (int)BIT(w, 29), imm5 = (int)BITS(w, 20, 16), imm4 = (int)BITS(w, 14, 11);
    int n = (int)BITS(w, 9, 5), d = (int)(w & 31);
    if ((imm5 & 0xF) == 0) return 0;
    int size = __builtin_ctz((unsigned)imm5), idx = imm5 >> (size + 1);
    if (op) {                                       /* INS (elemento) */
        if (!q) return 0;
        s_elem(t, n, imm4 >> size, size);
        xo m = VOE(d, idx << size);
        if (size == 0) x_mov8_mr(B, m, XAX); else if (size == 1) x_mov16_mr(B, m, XAX); else x_mov_mr(B, size == 3, m, XAX);
        return 1;
    }
    switch (imm4) {
    case 0: case 1:                                 /* DUP elemento / geral */
        if (size == 3 && !q) return 0;
        fl_clobber(t);
        if (imm4 == 0) s_elem(t, n, idx, size);
        else {
            int h = rx(t, n);
            if (size == 0) x_movzx8(B, XAX, XR(h));
            else if (size == 1) x_movzx16(B, XAX, XR(h));
            else x_mov_rr(B, size == 3, XAX, h);
        }
        s_replicate(t, size);
        s_vstore64(t, d, q);
        return 1;
    case 3: {                                       /* INS (geral) */
        if (!q) return 0;
        xo m = VOE(d, idx << size);
        if (n == 31) {
            if (size == 0) x_mov8_mi(B, m, 0); else if (size == 1) x_mov16_mi(B, m, 0); else x_mov_mi(B, size == 3, m, 0);
            return 1;
        }
        int h = rget(t, n);
        if (size == 0) x_mov8_mr(B, m, h); else if (size == 1) x_mov16_mr(B, m, h); else x_mov_mr(B, size == 3, m, h);
        return 1;
    }
    case 5: {                                       /* SMOV */
        if (size == 3 || (size == 2 && !q)) return 0;
        xo m = VOE(n, idx << size);
        int hd = wx(t, d);
        if (size == 0) x_movsx8(B, q, hd, m);
        else if (size == 1) x_movsx16(B, q, hd, m);
        else x_movsxd(B, hd, m);
        return 1;
    }
    case 7: {                                       /* UMOV */
        if (q ? size != 3 : size == 3) return 0;
        xo m = VOE(n, idx << size);
        int hd = wx(t, d);
        if (size == 0) x_movzx8(B, hd, m);
        else if (size == 1) x_movzx16(B, hd, m);
        else x_mov_rm(B, size == 3, hd, m);
        return 1;
    }
    }
    return 0;
}

static int s_modimm(T *t, a64_u32 w) {             /* MOVI/MVNI/ORR/BIC/FMOV (vetor, imediato) */
    int q = (int)BIT(w, 30), op = (int)BIT(w, 29), cmode = (int)BITS(w, 15, 12), o2 = (int)BIT(w, 11), d = (int)(w & 31);
    a64_u64 imm8 = (BITS(w, 18, 16) << 5) | BITS(w, 9, 5), imm = 0;
    int k = 0;                                      /* 0 MOVI, 1 MVNI, 2 ORR, 3 BIC */
    if (o2) {
        if (cmode != 0xF || op) return 0;
        a64_u64 h = ((imm8 >> 7) << 15) | ((((imm8 >> 6) & 1) ^ 1) << 14) | (((imm8 >> 6) & 1) ? 0x3000 : 0) | ((imm8 & 0x3F) << 6);
        imm = h * 0x0001000100010001ull;
    } else {
        switch (cmode >> 1) {
        case 0: case 1: case 2: case 3:
            imm = (imm8 << (8 * (cmode >> 1))) * 0x0000000100000001ull;
            k = (cmode & 1) ? (op ? 3 : 2) : op;
            break;
        case 4: case 5:
            imm = (imm8 << (8 * ((cmode >> 1) & 1))) * 0x0001000100010001ull;
            k = (cmode & 1) ? (op ? 3 : 2) : op;
            break;
        case 6:
            imm = ((cmode & 1) ? ((imm8 << 16) | 0xFFFF) : ((imm8 << 8) | 0xFF)) * 0x0000000100000001ull;
            k = op;
            break;
        default:
            if (!(cmode & 1)) {
                if (!op) imm = imm8 * 0x0101010101010101ull;
                else for (int b = 0; b < 8; b++) if ((imm8 >> b) & 1) imm |= 0xFFull << (8 * b);
            } else if (!op) {
                a64_u64 s = ((imm8 >> 7) << 31) | ((((imm8 >> 6) & 1) ^ 1) << 30) | (((imm8 >> 6) & 1) ? 0x3E000000ull : 0) | ((imm8 & 0x3F) << 19);
                imm = s * 0x0000000100000001ull;
            } else {
                if (!q) return 0;
                imm = ((imm8 >> 7) << 63) | ((((imm8 >> 6) & 1) ^ 1) << 62) | (((imm8 >> 6) & 1) ? 0x3FC0000000000000ull : 0) | ((imm8 & 0x3F) << 48);
            }
            break;
        }
    }
    if (k == 1) { imm = ~imm; k = 0; }
    if (k == 0) {
        if (!imm) { s_zero(t, 0); s_st(t, d, 0, 1); if (!q) {} return 1; }
        x_mov_ri(B, XAX, imm);
        s_vstore64(t, d, q);
        return 1;
    }
    fl_clobber(t);
    x_mov_ri(B, XAX, k == 2 ? imm : ~imm);
    for (int e = 0; e < 2; e++) {
        if (e && !q) { x_mov_mi(B, 1, VOE(d, 8), 0); break; }
        x_alu_mr(B, 1, k == 2 ? A_OR : A_AND, VOE(d, 8 * e), XAX);
    }
    return 1;
}

static int s_ext(T *t, a64_u32 w) {                /* EXT */
    int q = (int)BIT(w, 30), imm4 = (int)BITS(w, 14, 11), m = (int)BITS(w, 20, 16), n = (int)BITS(w, 9, 5), d = (int)(w & 31);
    if (BITS(w, 23, 22) || (!q && (imm4 & 8))) return 0;
    if (q) {
        s_ld(t, 0, n); s_ld(t, 1, m);
        s_shiftdq(t, 0, 0, imm4);
        if (imm4) { s_shiftdq(t, 1, 1, 16 - imm4); s_op(t, 0xEB, 0, 1); }
    } else {
        x_movq_ld(B, 0, VO(n)); x_movq_ld(B, 1, VO(m));
        s_op(t, 0x6C, 0, 1);                        /* [m_lo : n_lo] */
        s_shiftdq(t, 0, 0, imm4);
    }
    s_st(t, d, 0, q);
    return 1;
}

static int s_perm(T *t, a64_u32 w) {               /* só ZIP1/ZIP2 */
    int q = (int)BIT(w, 30), size = (int)BITS(w, 23, 22), opc = (int)BITS(w, 14, 12);
    int m = (int)BITS(w, 20, 16), n = (int)BITS(w, 9, 5), d = (int)(w & 31);
    if (opc != 3 && opc != 7) return s_uzptrn(t, q, size, opc, n, m, d);
    if (size == 3 && !q) return 0;
    static const unsigned lo[4] = { 0x60, 0x61, 0x62, 0x6C }, hi[4] = { 0x68, 0x69, 0x6A, 0x6D };
    s_ld(t, 0, n); s_ld(t, 1, m);
    if (q) s_op(t, opc == 3 ? lo[size] : hi[size], 0, 1);
    else { s_op(t, lo[size], 0, 1); if (opc == 7) s_shiftdq(t, 0, 0, 8); }
    s_st(t, d, 0, q);
    return 1;
}

/* constante de 128 bits em x a partir de dois u64 (usa xmm5 se x != 5) */
static void s_const2(T *t, int x, a64_u64 lo, a64_u64 hi) {
    x_mov_ri(B, XAX, lo);
    xop2(B, XF_66 | XF_W, 0x6E, x, XR(XAX));
    x_mov_ri(B, XAX, hi);
    xop2(B, XF_66 | XF_W, 0x6E, 5, XR(XAX));
    s_op(t, 0x6C, x, 5);                            /* punpcklqdq x, xmm5 */
}
static void s_pshufb(T *t, int x, int mask) { s_op38(t, 0x00, x, mask); }
/* deslocamento de todas as lanes de x por imediato: kind 0 = lógico à esquerda, 1 = lógico à
 * direita, 2 = aritmético à direita. Bytes emulados com psllw/psrlw + máscara. Usa xmm4. */
static int s_shimm(T *t, int x, int eb, int kind, int sh) {
    static const int ext[3] = { 6, 2, 4 };          /* /6 shl, /2 shr, /4 sar */
    if (!sh) return 1;
    if (eb == 8) {
        if (sh >= 8) { if (kind != 2) { s_zero(t, x); return 1; } sh = 7; }
        xop2(B, XF_66, 0x71, kind == 0 ? 6 : 2, XR(x)); xe8(B, (a64_u8)sh);    /* psllw/psrlw */
        a64_u64 m = kind == 0 ? (0xFFull << sh) & 0xFF : 0xFFull >> sh;
        s_const(t, 4, m * 0x0101010101010101ull);
        s_op(t, 0xDB, x, 4);
        if (kind == 2) {                            /* sinal: (t ^ s) - s, s = 0x80 >> sh */
            s_const(t, 4, (0x80ull >> sh) * 0x0101010101010101ull);
            s_op(t, 0xEF, x, 4);
            s_op(t, 0xF8, x, 4);                    /* psubb */
        }
        return 1;
    }
    /* psraq não existe no SSE: desloca lógico e preenche com o sinal do qword
     * (psrad 31 + pshufd 0xF5 copia o sinal de cada metade de 64 para as duas dwords).
     * sh >= 64 vira 63: o resultado é 0 ou -1, igual ao deslocamento pela largura. */
    if (eb == 64 && kind == 2) {
        if (sh >= 64) sh = 63;
        x_movdqa_ld(B, 4, XR(x));
        xop2(B, XF_66, 0x73, 2, XR(x)); xe8(B, (a64_u8)sh);          /* psrlq */
        xop2(B, XF_66, 0x72, 4, XR(4)); xe8(B, 31);                  /* psrad 31 */
        xop2(B, XF_66, 0x70, 4, XR(4)); xe8(B, 0xF5);                /* sinal do qword nas duas dwords */
        xop2(B, XF_66, 0x73, 6, XR(4)); xe8(B, (a64_u8)(64 - sh));   /* psllq: bits de sinal acima */
        s_op(t, 0xEB, x, 4);
        return 1;
    }
    if (sh >= eb) { if (kind != 2) { s_zero(t, x); return 1; } sh = eb - 1; }
    xop2(B, XF_66, eb == 16 ? 0x71 : eb == 32 ? 0x72 : 0x73, ext[kind], XR(x));
    xe8(B, (a64_u8)sh);
    return 1;
}
/* máscara pshufb que leva a metade baixa de cada lane de eb bits para os 8 bytes de baixo */
static a64_u64 s_narrowmask(int eb) {
    a64_u64 m = 0;
    int hb = eb / 16, k = 0;                        /* bytes por meia lane */
    for (int e = 0; e < 8 / hb; e++)
        for (int b = 0; b < hb; b++) m |= (a64_u64)(e * (eb / 8) + b) << (8 * k++);
    return m;
}
/* ---------------------------------------------------------------------------------------------
 * Saturantes e arredondados. QC (FPSR bit 27) liga quando alguma lane saturou: comparo o
 * resultado saturado com o resultado sem saturação (wrap ou estreitamento truncado).
 * ------------------------------------------------------------------------------------------- */
#define FPSR_QC 0x08000000
/* xmm0 = saturado, xmm1 = sem saturação: QC se alguma lane difere (usa xmm2, rax) */
static void s_qc(T *t) {
    fl_clobber(t);
    x_movdqa_ld(B, 2, XR(0));
    s_op(t, 0x74, 2, 1);                            /* pcmpeqb */
    xop2(B, XF_66, 0xD7, XAX, XR(2));               /* pmovmskb */
    x_alu_ri(B, 0, A_CMP, XR(XAX), 0xFFFF);
    a64_u8 *j = x_jcc8(B, CC_E);
    x_alu_ri(B, 0, A_OR, XM(RCPU, OFF_FPSR), FPSR_QC);
    x_patch8(j, t->b.p);
}
/* SQADD UQADD SQSUB UQSUB em B e H (paddsb/paddusb/psubsb/psubusb, versões w) */
/* x = todos os bits iguais ao bit de sinal de cada lane de 32/64 bits */
static void s_signmask(T *t, int x, int eb) {
    xop2(B, XF_66, 0x72, 4, XR(x)); xe8(B, 31);     /* psrad 31 */
    if (eb == 64) { xop2(B, XF_66, 0x70, x, XR(x)); xe8(B, 0xF5); }   /* pshufd: copia o dword de cima */
}
/* núcleo de SQADD/UQADD/SQSUB/UQSUB de 32/64 bits: xmm0 = a, xmm1 = b → xmm0 saturado, QC */
static void s_qaddsub_core(T *t, int u, int size, int sub) {
    int eb = size == 2 ? 32 : 64;
    unsigned add = eb == 32 ? 0xFE : 0xD4, subo = eb == 32 ? 0xFA : 0xFB;
    x_movdqa_ld(B, 2, XR(0));                       /* xmm2 = a, xmm1 = b */
    s_op(t, sub ? subo : add, 0, 1);                /* xmm0 = r (com volta) */
    if (u) {                                        /* estouro: r <u a (soma) / a <u b (subtração) */
        s_const(t, 4, eb == 32 ? 0x8000000080000000ull : 0x8000000000000000ull);
        x_movdqa_ld(B, 3, XR(sub ? 1 : 2)); s_op(t, 0xEF, 3, 4);    /* maior: a (soma) / b (subtração) */
        x_movdqa_ld(B, 5, XR(sub ? 2 : 0)); s_op(t, 0xEF, 5, 4);    /* menor: r (soma) / a (subtração) */
        s_cmp(t, 0, size, 3, 5);                    /* xmm3 = estourou */
        x_movdqa_ld(B, 1, XR(0));                   /* xmm1 = r com volta (para o QC) */
        if (sub) { s_op(t, 0xDF, 3, 0); x_movdqa_ld(B, 0, XR(3)); }   /* 0 onde estourou */
        else s_op(t, 0xEB, 0, 3);                   /* todos 1 onde estourou */
    } else {                                        /* com sinal */
        x_movdqa_ld(B, 3, XR(2)); s_op(t, 0xEF, 3, 0);              /* a ^ r */
        x_movdqa_ld(B, 4, XR(sub ? 2 : 1)); s_op(t, 0xEF, 4, sub ? 1 : 0);   /* soma: b ^ r; subtração: a ^ b */
        s_op(t, 0xDB, 3, 4);
        s_signmask(t, 3, eb);                       /* xmm3 = estourou */
        s_signmask(t, 2, eb);                       /* xmm2 = sinal de a */
        s_const(t, 4, eb == 32 ? 0x7FFFFFFF7FFFFFFFull : 0x7FFFFFFFFFFFFFFFull);
        s_op(t, 0xEF, 2, 4);                        /* saturado = sinal(a) ^ MAX */
        x_movdqa_ld(B, 1, XR(0));                   /* xmm1 = r com volta (para o QC) */
        s_op(t, 0xDB, 2, 3);
        s_op(t, 0xDF, 3, 0);                        /* ~estouro & r */
        s_op(t, 0xEB, 3, 2);
        x_movdqa_ld(B, 0, XR(3));
    }
    s_qc(t);
}
/* SQADD UQADD SQSUB UQSUB em lanes de 32/64 bits: estouro pelos bits de sinal; QC se algum */
static int s_qaddsub_sd(T *t, int q, int u, int size, int sub, int n, int m, int d) {
    int eb = size == 2 ? 32 : 64;
    if (eb == 64 && !q) return 0;
    if (u && eb == 64 && !jit_g.sse42) return 0;    /* comparação sem sinal de 64 bits */
    if (q) { s_ld(t, 0, n); s_ld(t, 1, m); } else { x_movq_ld(B, 0, VO(n)); x_movq_ld(B, 1, VO(m)); }
    s_qaddsub_core(t, u, size, sub);
    s_st(t, d, 0, q);
    return 1;
}
/* operando m de uma instrução por elemento (lane >= 0) ou vetorial em xmm1; size 1 = H, 2 = S */
static void s_ld_m(T *t, int q, int size, int m, int lane) {
    if (lane < 0) { if (q) s_ld(t, 1, m); else x_movq_ld(B, 1, VO(m)); return; }
    if (size == 2) { xop2(B, XF_66, 0x70, 1, VO(m)); xe8(B, (a64_u8)(lane * 0x55)); return; }
    fl_clobber(t);                                  /* o imul do s_replicate destrói o EFLAGS (e o spill, o rax) */
    x_movzx16(B, XAX, VOE(m, 2 * lane));
    s_replicate(t, 1);
    xop2(B, XF_66 | XF_W, 0x6E, 1, XR(XAX));
    s_op(t, 0x6C, 1, 1);
}
/* SQDMULH / SQRDMULH de S: (a*b [+ 2^30]) >> 31 com pmuldq nas lanes pares e ímpares; só
 * MIN × MIN satura (→ MAX, QC). */
static int s_qdmulh_s(T *t, int q, int rnd, int n, int m, int lane, int d) {
    if (!jit_g.sse41) return 0;
    if (q) s_ld(t, 0, n); else x_movq_ld(B, 0, VO(n));
    s_ld_m(t, q, 2, m, lane);
    s_const(t, 4, 0x8000000080000000ull);
    x_movdqa_ld(B, 2, XR(0)); s_op(t, 0x76, 2, 4);
    x_movdqa_ld(B, 3, XR(1)); s_op(t, 0x76, 3, 4);
    s_op(t, 0xDB, 2, 3);                            /* xmm2 = lanes que saturam */
    xop2(B, XF_66, 0x70, 4, XR(0)); xe8(B, 0xF5);   /* ímpares nas posições pares */
    xop2(B, XF_66, 0x70, 5, XR(1)); xe8(B, 0xF5);
    x_movdqa_ld(B, 3, XR(0));
    s_op38(t, 0x28, 3, 1);                          /* pmuldq: produtos das pares */
    s_op38(t, 0x28, 4, 5);                          /* das ímpares */
    if (rnd) { s_const(t, 0, 0x40000000ull); s_op(t, 0xD4, 3, 0); s_op(t, 0xD4, 4, 0); }
    xop2(B, XF_66, 0x73, 2, XR(3)); xe8(B, 31);     /* psrlq 31: bits 62:31 no dword baixo */
    xop2(B, XF_66, 0x73, 2, XR(4)); xe8(B, 31);
    xop2(B, XF_66, 0x73, 6, XR(4)); xe8(B, 32);     /* ímpares no dword alto */
    s_const(t, 0, 0x00000000FFFFFFFFull);
    s_op(t, 0xDB, 0, 3);
    s_op(t, 0xEB, 0, 4);
    s_op(t, 0xEF, 0, 2);                            /* 0x80000000 → 0x7FFFFFFF nas saturadas */
    x_movdqa_ld(B, 1, XR(0)); s_op(t, 0xEF, 1, 2);
    s_qc(t);
    s_st(t, d, 0, q);
    return 1;
}
/* SQDMULL / SQDMLAL / SQDMLSL (acc 0/1/2) de H→S e S→D, vetor ("2" = metade de cima) ou por
 * elemento. 2ab só estoura em MIN × MIN (→ MAX, QC); o acúmulo é o SQADD/SQSUB largo. */
static int s_sqdmull(T *t, int q, int size, int acc, int n, int m, int lane, int d) {
    if (!jit_g.sse41 || (size != 1 && size != 2)) return 0;
    x_movq_ld(B, 0, q ? VOE(n, 8) : VO(n));
    if (lane < 0) x_movq_ld(B, 1, q ? VOE(m, 8) : VO(m)); else s_ld_m(t, 1, size, m, lane);
    s_const(t, 4, size == 1 ? 0x8000800080008000ull : 0x8000000080000000ull);
    unsigned eq = size == 1 ? 0x75 : 0x76, wid = size == 1 ? 0x23 : 0x25;   /* pmovsxwd / pmovsxdq */
    x_movdqa_ld(B, 2, XR(0)); s_op(t, eq, 2, 4);
    x_movdqa_ld(B, 3, XR(1)); s_op(t, eq, 3, 4);
    s_op(t, 0xDB, 2, 3);
    s_op38(t, wid, 0, 0); s_op38(t, wid, 1, 1); s_op38(t, wid, 2, 2);
    if (size == 1) { s_op38(t, 0x40, 0, 1); s_op(t, 0xFE, 0, 0); }   /* pmulld; dobro */
    else { s_op38(t, 0x28, 0, 1); s_op(t, 0xD4, 0, 0); }               /* pmuldq; dobro */
    s_op(t, 0xEF, 0, 2);
    x_movdqa_ld(B, 1, XR(0)); s_op(t, 0xEF, 1, 2);
    s_qc(t);
    if (acc) {
        x_movdqa_ld(B, 1, XR(0));
        s_ld(t, 0, d);
        s_qaddsub_core(t, 0, size + 1, acc == 2);
    }
    s_st(t, d, 0, 1);
    return 1;
}
/* SQDMULH / SQRDMULH em H: (2ab) >> 16 [arredondado]; só 0x8000 × 0x8000 satura (→ 0x7FFF, QC) */
static int s_qdmulh_hl(T *t, int q, int rnd, int n, int m, int lane, int d);
static int s_qdmulh_h(T *t, int q, int rnd, int n, int m, int d) { return s_qdmulh_hl(t, q, rnd, n, m, -1, d); }
static int s_qdmulh_hl(T *t, int q, int rnd, int n, int m, int lane, int d) {
    if (rnd && !jit_g.ssse3) return 0;
    if (q) s_ld(t, 0, n); else x_movq_ld(B, 0, VO(n));
    s_ld_m(t, q, 1, m, lane);
    s_const(t, 4, 0x8000800080008000ull);
    x_movdqa_ld(B, 2, XR(0)); s_op(t, 0x75, 2, 4);  /* a == 0x8000 */
    x_movdqa_ld(B, 3, XR(1)); s_op(t, 0x75, 3, 4);
    s_op(t, 0xDB, 2, 3);                            /* xmm2 = lanes que saturam */
    if (rnd) s_op38(t, 0x0B, 0, 1);                 /* pmulhrsw */
    else {
        x_movdqa_ld(B, 3, XR(0));
        s_op(t, 0xE5, 0, 1);                        /* pmulhw: alto */
        s_op(t, 0xD5, 3, 1);                        /* pmullw: baixo */
        xop2(B, XF_66, 0x71, 6, XR(0)); xe8(B, 1);  /* alto << 1 */
        xop2(B, XF_66, 0x71, 2, XR(3)); xe8(B, 15); /* baixo >> 15 */
        s_op(t, 0xEB, 0, 3);
    }
    s_op(t, 0xEF, 0, 2);                            /* 0x8000 ^ 0xFFFF = 0x7FFF nas que saturam */
    x_movdqa_ld(B, 1, XR(0)); s_op(t, 0xEF, 1, 2);  /* xmm1 difere de xmm0 exatamente nas saturadas */
    s_qc(t);
    s_st(t, d, 0, q);
    return 1;
}

static int s_qaddsub(T *t, int q, int u, int size, int sub, int n, int m, int d) {
    if (size > 1) return s_qaddsub_sd(t, q, u, size, sub, n, m, d);
    static const unsigned sat[2][2][2] = { { { 0xEC, 0xDC }, { 0xE8, 0xD8 } }, { { 0xED, 0xDD }, { 0xE9, 0xD9 } } };
    static const unsigned wrap[2][2] = { { 0xFC, 0xF8 }, { 0xFD, 0xF9 } };
    if (q) { s_ld(t, 0, n); s_ld(t, 3, m); } else { x_movq_ld(B, 0, VO(n)); x_movq_ld(B, 3, VO(m)); }
    x_movdqa_ld(B, 1, XR(0));
    s_op(t, sat[size][sub][u], 0, 3);
    s_op(t, wrap[size][sub], 1, 3);
    s_qc(t);
    s_st(t, d, 0, q);
    return 1;
}
/* deslocamento arredondado à direita de x (lanes de eb): (x >> sh) + ((x >> (sh-1)) & 1).
 * Exato sem alargar (é floor(x/2^sh + 1/2)). kind 1 sem sinal, 2 com sinal. Usa xmm3, xmm4. */
static int s_rshr(T *t, int x, int eb, int kind, int sh) {
    x_movdqa_ld(B, 3, XR(x));
    if (!s_shimm(t, x, eb, kind, sh)) return 0;
    s_shimm(t, 3, eb, 1, sh - 1);
    a64_u64 one = eb == 8 ? 0x0101010101010101ull : eb == 16 ? 0x0001000100010001ull : eb == 32 ? 0x0000000100000001ull : 1;
    s_const(t, 4, one);
    s_op(t, 0xDB, 3, 4);
    s_op(t, eb == 8 ? 0xFC : eb == 16 ? 0xFD : eb == 32 ? 0xFE : 0xD4, x, 3);
    return 1;
}
/* SQXTN UQXTN SQXTUN (e as formas "2") de H→B e S→H */
static int s_qxtn_x(T *t, int q, int u, int op, int size, int n, int d, int pre);
static int s_qxtn(T *t, int q, int u, int op, int size, int n, int d) { return s_qxtn_x(t, q, u, op, size, n, d, 0); }
static int s_qxtn_ok(int u, int op, int size) {
    if (size > 1 || !jit_g.ssse3) return 0;
    int un = op == 0x12 && u, uu = op == 0x14 && u;
    return !((uu || (un && size == 1)) && !jit_g.sse41);
}
/* pre: a entrada (lanes largas) já está em xmm0 */
static int s_qxtn_x(T *t, int q, int u, int op, int size, int n, int d, int pre) {
    if (!s_qxtn_ok(u, op, size)) return 0;
    int un = op == 0x12 && u;                       /* SQXTUN: com sinal → sem sinal */
    int uu = op == 0x14 && u;                       /* UQXTN: sem sinal → sem sinal */
    if (!pre) s_ld(t, 0, n);
    x_movdqa_ld(B, 1, XR(0));
    if (uu) {                                       /* min(x, máximo) e depois o pack sem sinal */
        s_const(t, 2, size == 0 ? 0x00FF00FF00FF00FFull : 0x0000FFFF0000FFFFull);
        if (size == 0) s_op38(t, 0x3A, 0, 2); else s_op38(t, 0x3B, 0, 2);   /* pminuw / pminud */
    }
    s_zero(t, 2);
    if (size == 0) s_op(t, (un || uu) ? 0x67 : 0x63, 0, 2);   /* packuswb / packsswb */
    else if (un || uu) s_op38(t, 0x2B, 0, 2);                 /* packusdw */
    else s_op(t, 0x6B, 0, 2);                                 /* packssdw */
    /* QC: o resultado (8 bytes baixos de xmm0) re-alargado tem que ser igual ao original (xmm1) */
    static const unsigned lo[2] = { 0x60, 0x61 }, eq[2] = { 0x75, 0x76 };
    x_movq_ld(B, 2, XR(0));
    s_zero(t, 3);
    if (!un && !uu) s_cmp(t, 0, size, 3, 2);           /* SQXTN: estende o sinal */
    s_op(t, lo[size], 2, 3);
    s_op(t, eq[size], 2, 1);                        /* pcmpeqw / pcmpeqd com o original */
    fl_clobber(t);
    xop2(B, XF_66, 0xD7, XAX, XR(2));
    x_alu_ri(B, 0, A_CMP, XR(XAX), 0xFFFF);
    a64_u8 *jq = x_jcc8(B, CC_E);
    x_alu_ri(B, 0, A_OR, XM(RCPU, OFF_FPSR), FPSR_QC);
    x_patch8(jq, t->b.p);
    if (!q) { s_st(t, d, 0, 0); return 1; }
    x_movq_st(B, VOE(d, 8), 0);
    return 1;
}
/* ADDHN SUBHN RADDHN RSUBHN (e as formas "2"): metade de cima de (n ± m [+ arredondamento]) */
static int s_addhn(T *t, int q, int u, int size, int sub, int n, int m, int d) {
    if (size == 3 || !jit_g.ssse3) return 0;
    int wb = 16 << size;
    static const unsigned add[3] = { 0xFD, 0xFE, 0xD4 }, subo[3] = { 0xF9, 0xFA, 0xFB };
    s_ld(t, 0, n); s_ld(t, 1, m);
    s_op(t, sub ? subo[size] : add[size], 0, 1);
    if (u) {                                        /* + 1 << (eb - 1), módulo 2*eb como no ARM */
        a64_u64 r = wb == 16 ? 0x0080008000800080ull : wb == 32 ? 0x0000800000008000ull : 0x0000000080000000ull;
        s_const(t, 2, r);
        s_op(t, add[size], 0, 2);
    }
    s_shimm(t, 0, wb, 1, wb / 2);
    s_const2(t, 1, s_narrowmask(wb), 0x8080808080808080ull);
    s_pshufb(t, 0, 1);
    if (!q) { s_st(t, d, 0, 0); return 1; }
    x_movq_st(B, VOE(d, 8), 0);
    return 1;
}

/* SQSHL / UQSHL / SQSHLU por imediato (op 0x0E e 0x0C), vetor ou escalar de qualquer largura.
 * y = x << sh (com perda); a lane não satura quando desfazer o deslocamento devolve x
 * (aritmético para SQSHL, lógico para UQSHL/SQSHLU). SQSHLU: x < 0 satura em 0.
 * QC sai da máscara "ok" (o valor saturado pode coincidir com o y perdido, então não comparo
 * resultados). Usa xmm0..xmm4 e rax. */
static int s_qshl_imm(T *t, int q, int u, int op, int eb, int sh, int n, int d, int scalar) {
    int sz = eb == 8 ? 0 : eb == 16 ? 1 : eb == 32 ? 2 : 3;
    int sgn = op == 0x0E && !u, su = op == 0x0C;
    if (op == 0x0C && !u) return 0;
    if (sz == 3 && (!jit_g.sse41 || (su && !jit_g.sse42))) return 0;   /* antes de emitir qualquer byte */
    if (scalar || !q) x_movq_ld(B, 0, VO(n)); else s_ld(t, 0, n);
    x_movdqa_ld(B, 1, XR(0));
    s_shimm(t, 1, eb, 0, sh);                       /* y */
    x_movdqa_ld(B, 2, XR(1));
    s_shimm(t, 2, eb, sgn ? 2 : 1, sh);             /* y desfeito */
    s_cmp(t, 1, sz, 2, 0);                          /* xmm2 = ok (sem perda) */
    if (su) {                                       /* ok &= x >= 0 */
        s_zero(t, 3);
        s_cmp(t, 0, sz, 3, 0);                      /* xmm3 = 0 > x */
        xop2(B, XF_66, 0xDF, 3, XR(2));             /* pandn: xmm3 = ~neg & ok */
        x_movdqa_ld(B, 2, XR(3));
    }
    /* QC: alguma lane do resultado sem ok */
    fl_clobber(t);
    xop2(B, XF_66, 0xD7, XAX, XR(2));               /* pmovmskb */
    int req = scalar ? (1 << (eb / 8)) - 1 : q ? 0xFFFF : 0xFF;
    x_alu_ri(B, 0, A_AND, XR(XAX), req);
    x_alu_ri(B, 0, A_CMP, XR(XAX), req);
    a64_u8 *j = x_jcc8(B, CC_E);
    x_alu_ri(B, 0, A_OR, XM(RCPU, OFF_FPSR), FPSR_QC);
    x_patch8(j, t->b.p);
    if (sgn) {                                      /* saturado: (x >> (eb-1)) ^ MAX */
        x_movdqa_ld(B, 3, XR(0));
        s_shimm(t, 3, eb, 2, eb - 1);
        static const a64_u64 mx[4] = { 0x7F7F7F7F7F7F7F7Full, 0x7FFF7FFF7FFF7FFFull, 0x7FFFFFFF7FFFFFFFull, 0x7FFFFFFFFFFFFFFFull };
        s_const(t, 4, mx[sz]);
        s_op(t, 0xEF, 3, 4);
        s_op(t, 0xDB, 1, 2);                        /* y & ok */
        xop2(B, XF_66, 0xDF, 2, XR(3));             /* ~ok & sat */
        s_op(t, 0xEB, 1, 2);
    } else {                                        /* saturado = tudo 1; SQSHLU negativo = 0 */
        if (su) { x_movdqa_ld(B, 4, XR(0)); s_zero(t, 3); s_cmp(t, 0, sz, 3, 4); }   /* xmm3 = neg */
        s_ones(t, 4);
        s_op(t, 0xEF, 4, 2);                        /* ~ok */
        s_op(t, 0xEB, 1, 4);                        /* y | ~ok */
        if (su) xop2(B, XF_66, 0xDF, 3, XR(1)), x_movdqa_ld(B, 1, XR(3));   /* & ~neg */
    }
    if (scalar && eb < 64) { s_const2(t, 4, eb == 32 ? 0xFFFFFFFFull : eb == 16 ? 0xFFFFull : 0xFFull, 0); s_op(t, 0xDB, 1, 4); }
    s_st(t, d, 1, q && !scalar);
    return 1;
}
static int s_shift(T *t, a64_u32 w) {              /* AdvSIMD vetorial, deslocamento por imediato */
    int q = (int)BIT(w, 30), u = (int)BIT(w, 29), immh = (int)BITS(w, 22, 19), op = (int)BITS(w, 15, 11);
    int hb = (int)BITS(w, 22, 16), n = (int)BITS(w, 9, 5), d = (int)(w & 31);
    int eb = (immh & 8) ? 64 : (immh & 4) ? 32 : (immh & 2) ? 16 : 8;
    int rsh = 2 * eb - hb, lsh = hb - eb;
    if (op == 0x00 || op == 0x02 || (op == 0x0A && !u)) {   /* SSHR USHR SSRA USRA SHL */
        if (eb == 64 && !q) return 0;
        s_ld(t, 0, n);
        if (op == 0x0A) s_shimm(t, 0, eb, 0, lsh);
        else s_shimm(t, 0, eb, u ? 1 : 2, rsh);
        if (op == 0x02) {
            s_ld(t, 1, d);
            s_op(t, eb == 8 ? 0xFC : eb == 16 ? 0xFD : eb == 32 ? 0xFE : 0xD4, 0, 1);
        }
        s_st(t, d, 0, q);
        return 1;
    }
    if (op == 0x04 || op == 0x06) {               /* SRSHR URSHR SRSRA URSRA */
        if (eb == 64 && !q) return 0;
        s_ld(t, 0, n);
        s_rshr(t, 0, eb, u ? 1 : 2, rsh);
        if (op == 0x06) { s_ld(t, 1, d); s_op(t, eb == 8 ? 0xFC : eb == 16 ? 0xFD : eb == 32 ? 0xFE : 0xD4, 0, 1); }
        s_st(t, d, 0, q);
        return 1;
    }
    if (op == 0x11 && !u) {                         /* RSHRN / RSHRN2 */
        if (eb == 64 || !jit_g.ssse3) return 0;
        s_ld(t, 0, n);
        s_rshr(t, 0, 2 * eb, 1, rsh);
        s_const2(t, 1, s_narrowmask(2 * eb), 0x8080808080808080ull);
        s_pshufb(t, 0, 1);
        if (!q) { s_st(t, d, 0, 0); return 1; }
        x_movq_st(B, VOE(d, 8), 0);
        return 1;
    }
    if (op == 0x0C || op == 0x0E) {                 /* SQSHLU / SQSHL / UQSHL (imediato) */
        if (eb == 64 && !q) return 0;
        return s_qshl_imm(t, q, u, op, eb, lsh, n, d, 0);
    }
    if ((op == 0x1F || op == 0x1C) && eb >= 32) {    /* FCVTZS/FCVTZU e SCVTF/UCVTF de ponto fixo */
        if (eb == 64 && !q) return 0;
        int dbl = eb == 64, fb = rsh;
        if (op == 0x1F) return (u && dbl) ? 0 : s_fcvt_vec_f(t, q, dbl, u, 3, n, d, 0, fb);
        if (!s_scvtf(t, q, u, dbl, n, d, 0)) return 0;
        /* escala por 2^-fbits: exata (o resultado nunca fica subnormal: |x| >= 2^-64) */
        s_ld(t, 0, d);
        if (dbl) s_const(t, 2, (a64_u64)(1023 - fb) << 52); else s_const(t, 2, (a64_u64)(127 - fb) << 23 | (a64_u64)(127 - fb) << 55);
        xop2(B, dbl ? XF_66 : 0, 0x59, 0, XR(2));
        s_st(t, d, 0, q);
        return 1;
    }
    if (u && (op == 0x08 || op == 0x0A)) {          /* SRI / SLI: insere os bits deslocados */
        if (eb == 64 && !q) return 0;
        int left = op == 0x0A, sh = left ? lsh : rsh;
        s_ld(t, 0, n);
        s_shimm(t, 0, eb, left ? 0 : 1, sh);
        s_ones(t, 1);
        s_shimm(t, 1, eb, left ? 0 : 1, sh);        /* bits que vêm de n */
        s_ld(t, 2, d);
        xop2(B, XF_66, 0xDF, 1, XR(2));             /* ~máscara & d */
        s_op(t, 0xEB, 0, 1);
        s_st(t, d, 0, q);
        return 1;
    }
    if (op >= 0x10 && op <= 0x13 && (u || op >= 0x12) && eb < 32) {   /* SQ(R)SHRN UQ(R)SHRN SQ(R)SHRUN */
        int rnd = op & 1, sgn = !(u && op >= 0x12);  /* UQ*: lógico */
        int nop = op >= 0x12 ? 0x14 : 0x12, nu = u;  /* SQXTN / UQXTN / SQXTUN */
        int size = eb == 8 ? 0 : 1;
        if (!s_qxtn_ok(nu, nop, size)) return 0;
        s_ld(t, 0, n);
        if (rnd) s_rshr(t, 0, 2 * eb, sgn ? 2 : 1, rsh); else s_shimm(t, 0, 2 * eb, sgn ? 2 : 1, rsh);
        return s_qxtn_x(t, q, nu, nop, size, n, d, 1);
    }
    if (op == 0x14) {                               /* SSHLL/USHLL (UXTL/SXTL): alarga a metade Q */
        if (eb == 64) return 0;
        static const unsigned lo[3] = { 0x60, 0x61, 0x62 };
        int sz = eb == 8 ? 0 : eb == 16 ? 1 : 2;
        if (q) x_movq_ld(B, 0, VOE(n, 8)); else x_movq_ld(B, 0, VO(n));
        s_zero(t, 1);
        if (!u) s_cmp(t, 0, sz, 1, 0);              /* xmm1 = (0 > x): extensão de sinal */
        s_op(t, lo[sz], 0, 1);                      /* intercala com zeros / sinal */
        s_shimm(t, 0, 2 * eb, 0, lsh);
        s_st(t, d, 0, 1);
        return 1;
    }
    if (op == 0x10 && !u) {                         /* SHRN / SHRN2 */
        if (eb == 64 || !jit_g.ssse3) return 0;
        s_ld(t, 0, n);
        s_shimm(t, 0, 2 * eb, 1, rsh);
        s_const2(t, 1, s_narrowmask(2 * eb), 0x8080808080808080ull);
        s_pshufb(t, 0, 1);
        if (!q) { s_st(t, d, 0, 0); return 1; }
        x_movq_st(B, VOE(d, 8), 0);                 /* SHRN2: metade de cima, a de baixo fica */
        return 1;
    }
    return 0;
}

/* XTN / XTN2 (2misc op 0x12, U = 0) */
static int s_xtn(T *t, int q, int size, int n, int d) {
    if (size == 3 || !jit_g.ssse3) return 0;
    s_ld(t, 0, n);
    s_const2(t, 1, s_narrowmask(16 << size), 0x8080808080808080ull);
    s_pshufb(t, 0, 1);
    if (!q) { s_st(t, d, 0, 0); return 1; }
    x_movq_st(B, VOE(d, 8), 0);
    return 1;
}

/* TBL/TBX com 1 a 4 registradores de tabela (pshufb): índice >= 16*len → 0 (TBL) / mantém (TBX) */
static int s_tbl(T *t, a64_u32 w) {
    int q = (int)BIT(w, 30), m = (int)BITS(w, 20, 16), len = (int)BITS(w, 14, 13) + 1, tbx = (int)BIT(w, 12);
    int n = (int)BITS(w, 9, 5), d = (int)(w & 31);
    if (BITS(w, 23, 22) || !jit_g.ssse3) return 0;
    s_ld(t, 1, m);                                  /* índices */
    s_zero(t, 0);                                   /* resultado */
    s_const(t, 4, 0x7070707070707070ull);
    for (int k = 0; k < len; k++) {
        x_movdqa_ld(B, 2, XR(1));
        s_op(t, 0xDC, 2, 4);                        /* paddusb: >= 16 → bit 7 (zera no pshufb) */
        s_ld(t, 3, (n + k) & 31);
        s_pshufb(t, 3, 2);
        s_op(t, 0xEB, 0, 3);
        if (k + 1 < len) {                          /* índices -= 16 (os já usados viram >= 0xF0) */
            s_const(t, 5, 0x1010101010101010ull);
            s_op(t, 0xF8, 1, 5);
        }
    }
    if (tbx) {                                      /* fora da faixa: índice original >= 16*len */
        s_ld(t, 1, m);
        s_const(t, 4, (a64_u64)(16 * len - 1) * 0x0101010101010101ull);
        s_op(t, 0xD8, 1, 4);                        /* psubusb: != 0 ⇔ fora */
        s_zero(t, 4);
        s_op(t, 0x74, 1, 4);                        /* 0xFF onde está dentro */
        s_ld(t, 2, d);
        s_op(t, 0xDF, 1, 2);                        /* pandn: ~dentro & d */
        s_op(t, 0xEB, 0, 1);
    }
    s_st(t, d, 0, q);
    return 1;
}

/* UZP1/UZP2/TRN1/TRN2 (ZIP fica em s_perm) */
static int s_uzptrn(T *t, int q, int size, int opc, int n, int m, int d) {
    int eb = 8 << size, by = eb / 8;
    if (size == 3 && !q) return 0;
    if (opc == 1 || opc == 5) {                     /* UZP: elementos pares/ímpares */
        if (!jit_g.ssse3) return 0;
        int odd = opc == 5;
        a64_u64 lo = 0;                             /* pshufb: lanes pares (ou ímpares) → 8 bytes baixos */
        int k = 0;
        for (int e = 0; e < 16 / by && k < 8; e += 2)
            for (int b = 0; b < by; b++, k++) lo |= (a64_u64)((e + odd) * by + b) << (8 * k);
        if (q) {
            s_ld(t, 0, n); s_ld(t, 1, m);
            s_const2(t, 2, lo, 0x8080808080808080ull);
            s_pshufb(t, 0, 2); s_pshufb(t, 1, 2);
            s_op(t, 0x6C, 0, 1);                    /* punpcklqdq: pares de n : pares de m */
        } else {
            x_movq_ld(B, 0, VO(n)); x_movq_ld(B, 1, VO(m));
            s_op(t, 0x6C, 0, 1);                    /* 16 bytes = n_lo : m_lo */
            s_const2(t, 2, lo, 0x8080808080808080ull);
            s_pshufb(t, 0, 2);
        }
        s_st(t, d, 0, q);
        return 1;
    }
    if (opc == 2 || opc == 6) {                     /* TRN1 / TRN2 */
        int two = opc == 6;
        a64_u64 ev = 0;                             /* bytes das lanes pares */
        for (int b = 0; b < 8; b++) if (((b / by) & 1) == 0) ev |= 0xFFull << (8 * b);
        s_ld(t, 0, n); s_ld(t, 1, m);
        if (!two) s_shiftdq(t, 1, 1, by);           /* m[2i] → posição 2i+1 */
        else s_shiftdq(t, 0, 0, by);                /* n[2i+1] → posição 2i */
        if (size == 3) s_const2(t, 2, ~0ull, 0); else s_const(t, 2, ev);
        s_op(t, 0xDB, 0, 2);                        /* n nas lanes pares */
        s_op(t, 0xDF, 2, 1);                        /* m nas ímpares (pandn: ~par & m) */
        s_op(t, 0xEB, 0, 2);
        s_st(t, d, 0, q);
        return 1;
    }
    return 0;
}

/* FMOV (geral) e FMOV (registrador): cópias de bits */
static int s_fmov(T *t, a64_u32 w) {
    if ((w & 0x7F20FC00) == 0x1E200000) {          /* conversão FP ↔ inteiro com opcode 110/111 */
        int sf = (int)BIT(w, 31), type = (int)BITS(w, 23, 22), rmode = (int)BITS(w, 20, 19), opc = (int)BITS(w, 18, 16);
        int n = (int)BITS(w, 9, 5), d = (int)(w & 31);
        if (BIT(w, 29) || (opc != 6 && opc != 7)) return 0;
        int bytes, hi = 0;
        if (type == 0 && !sf && rmode == 0) bytes = 4;
        else if (type == 1 && sf && rmode == 0) bytes = 8;
        else if (type == 2 && sf && rmode == 1) { bytes = 8; hi = 1; }
        else if (type == 3 && rmode == 0) bytes = 2;
        else return 0;
        if (opc == 6) {                             /* FMOV Rd, Vn */
            int hd = wx(t, d);
            xo m = VOE(n, hi ? 8 : 0);
            if (bytes == 2) x_movzx16(B, hd, m); else x_mov_rm(B, bytes == 8, hd, m);
            return 1;
        }
        if (n == 31) x_mov_ri(B, XAX, 0);           /* FMOV Vd, Rn */
        else {
            int hn = rget(t, n);
            if (bytes == 2) x_movzx16(B, XAX, XR(hn)); else x_mov_rr(B, bytes == 8, XAX, hn);
        }
        if (hi) x_mov_mr(B, 1, VOE(d, 8), XAX);
        else s_wsc_rax(t, d);
        return 1;
    }
    if ((w & 0xFF3FFC00) == 0x1E204000) {          /* FMOV (registrador) */
        int type = (int)BITS(w, 23, 22), n = (int)BITS(w, 9, 5), d = (int)(w & 31);
        if (type == 2) return 0;
        if (type == 0) x_mov_rm(B, 0, XAX, VO(n));
        else if (type == 1) x_mov_rm(B, 1, XAX, VO(n));
        else x_movzx16(B, XAX, VO(n));
        s_wsc_rax(t, d);
        return 1;
    }
    return 0;
}

/* LD1/ST1 (múltiplas estruturas, 1 a 4 registradores), com e sem pós-índice */
static int s_ldst_multi(T *t, a64_u32 w) {
    int q = (int)BIT(w, 30), L = (int)BIT(w, 22), post = (int)BIT(w, 23), opcode = (int)BITS(w, 15, 12);
    int rm = (int)BITS(w, 20, 16), rn = (int)BITS(w, 9, 5), rt = (int)(w & 31);
    if (!post && rm) return 0;
    int nr, selem = 1, size = (int)BITS(w, 11, 10);
    switch (opcode) {
    case 7: nr = 1; break; case 10: nr = 2; break; case 6: nr = 3; break; case 2: nr = 4; break;
    case 8: nr = 2; selem = 2; break; case 4: nr = 3; selem = 3; break; case 0: nr = 4; selem = 4; break;   /* LD2..LD4 */
    default: return 0;
    }
    if (selem > 1 && size == 3 && !q) return 0;
    int bytes = q ? 16 : 8;
    int hb = rget(t, rn);
    int noted = 0;
    /* o interpretador acessa elemento a elemento: se o intervalo cruza página, o efeito parcial
     * de uma falha seria outro; esse caso vai inteiro ao interpretador */
    fl_clobber_force(t);
    x_mov_rr(B, 0, XAX, hb);
    x_alu_ri(B, 0, A_AND, XR(XAX), 0xFFF);
    x_alu_ri(B, 0, A_CMP, XR(XAX), 0x1000 - nr * bytes);
    slow_if(t, CC_A);
    if (!L) { xmon_pre(t, XM(hb, 0), nr * bytes); hb = rget(t, rn); noted = 1; }
    if (selem > 1) {                                /* estruturas intercaladas: elemento a elemento */
        int eb = 1 << size, ne = bytes >> size;     /* tudo numa página: só o 1º acesso pode falhar */
        for (int e = 0; e < ne; e++)
            for (int s = 0; s < selem; s++) {
                xo mem = XM(hb, (e * selem + s) * eb), v = VOE((rt + s) & 31, e * eb);
                if (L) {
                    if (!e && !s) fp_mark(t);
                    if (size == 0) x_movzx8(B, XDX, mem); else if (size == 1) x_movzx16(B, XDX, mem); else x_mov_rm(B, size == 3, XDX, mem);
                    if (size == 0) x_mov8_mr(B, v, XDX); else if (size == 1) x_mov16_mr(B, v, XDX); else x_mov_mr(B, size == 3, v, XDX);
                } else {
                    if (size == 0) x_movzx8(B, XDX, v); else if (size == 1) x_movzx16(B, XDX, v); else x_mov_rm(B, size == 3, XDX, v);
                    if (!e && !s) fp_mark(t);
                    if (size == 0) x_mov8_mr(B, mem, XDX); else if (size == 1) x_mov16_mr(B, mem, XDX); else x_mov_mr(B, size == 3, mem, XDX);
                }
            }
        if (L && !q) for (int s = 0; s < selem; s++) x_mov_mi(B, 1, VOE((rt + s) & 31, 8), 0);
    } else     if (L) {
        for (int k = 0; k < nr; k++) {
            fp_mark(t);
            if (q) x_movdqu_ld(B, k, XM(hb, k * bytes)); else x_movq_ld(B, k, XM(hb, k * bytes));
        }
        for (int k = 0; k < nr; k++) x_movdqu_st(B, VO((rt + k) & 31), k);
    } else {
        for (int k = 0; k < nr; k++) {
            int v = (rt + k) & 31;
            if (q) { x_movdqu_ld(B, 0, VO(v)); fp_mark(t); x_movdqu_st(B, XM(hb, k * bytes), 0); }
            else { x_mov_rm(B, 1, XDX, VO(v)); fp_mark(t); x_mov_mr(B, 1, XM(hb, k * bytes), XDX); }
        }
    }
    if (post) {
        if (rm == 31) wb_base(t, rn, nr * bytes);
        else {
            int hm = rget(t, rm);
            int h = rget(t, rn);
            rdef(t, rn);
            x_lea(B, 1, h, XMI(h, hm, 0, 0));
        }
    }
    if (noted) xmon_post(t);
    return 1;
}

/* ---------------------------------------------------------------------------------------------
 * FP escalar nativo (S e D), só no caminho provadamente igual ao ARM; o resto pelo caminho lento
 * (a instrução inteira no interpretador, que usa as primitivas a64_fp_* da frente FP):
 *   - FPCR.RMode = RN e FZ = 0 (conferido em tempo de execução);
 *   - nenhuma flag do x86 além de PE (IE, DE = entrada denormal, ZE, OE, UE → lento);
 *   - resultado NaN/infinito ou minúsculo (expoente <= 1 e não zero) → lento (propagação de NaN e
 *     detecção de tininess diferem entre x86 e ARM);
 *   - PE → FPSR.IXC. Operações IEEE corretamente arredondadas: resultado idêntico.
 * MXCSR do host fica em 0x1F80 durante o código gerado (restabelecido depois de código C);
 * PE fica acumulado de propósito (IXC também é acumulado). [rsp] e [rsp+4] são rascunho (frame
 * do trampolim).
 * ------------------------------------------------------------------------------------------- */
#define OFF_FPCR ((int32_t)offsetof(a64_cpu, fpcr))
#define OFF_FPSR ((int32_t)offsetof(a64_cpu, fpsr))

static void mx_clean(T *t) {
    if (t->mxclean) return;
    x_mov_mi(B, 0, XM(XSP, 4), 0x1F80);
    xop2(B, 0, 0xAE, 2, XM(XSP, 4));                /* ldmxcsr [rsp+4] */
    t->mxclean = 1;
}
static void s_wsc_es(T *t, int d, int dbl) {        /* rax (S: zero-estendido) → V[d] zerando o resto */
    if (!dbl) x_mov_rr(B, 0, XAX, XAX);
    s_wsc_rax(t, d);
}

/* FMA3 (VEX.66.0F38 op /r, W = dbl): x = op(x, v, [r15 + disp]) — só base RCPU e disp32 */
static void vex_fma_m(T *t, unsigned op, int dbl, int x, int v, int32_t disp) {
    xe8(B, 0xC4);
    xe8(B, 0xC0 | 0x02);                            /* R̄=1 X̄=1 B̄=0 (r15), mapa 0F38 */
    xe8(B, (dbl ? 0x80 : 0) | ((~v & 0xF) << 3) | 0x01);   /* W vvvv̄ L=0 pp=66 */
    xe8(B, op);
    xe8(B, 0x80 | ((x & 7) << 3) | (RCPU & 7));
    xe32(B, (a64_u32)disp);
}

/* FCMP/FCMPE (S, D): sem NaN o ARM e o x86 não sinalizam nada (FZ = 0); NaN → interpretador.
 * Depois de ucomis: CF = menor, ZF = igual. NZCV: menor 1000, igual 0110, maior 0010.
 * Monta o formato x86 de reserved[14] direto: AH = N<<7 | Z<<6 | 2 | C, AL = V = 0. */
/* half de V[v] → S (dbl = 0, em eax) ou D (dbl = 1, em rax) sem F16C, exato: normal e inf/NaN pelo expoente
 * (+112 / +1008; 31 → 255 / 2047, a mantissa desloca, então o NaN continua quieto ou sinalizador como no
 * vcvtph2ps), subnormal por cvtsi2ss/sd da mantissa vezes 2^-24 (exatos), zero com sinal. *nan (se não NULL)
 * recebe o salto tomado quando a entrada é NaN. Usa rcx, rdx, xmm6 e xmm7; muda o EFLAGS. */
static void h2f_int(T *t, int v, int dbl, a64_u8 **nan) {
    x_movzx16(B, XAX, VO(v));
    x_mov_rr(B, 0, XDX, XAX);
    x_alu_ri(B, 0, A_AND, XR(XDX), 0x8000);
    x_shift_ri(B, dbl, S_SHL, XDX, dbl ? 48 : 16);  /* sinal */
    x_alu_ri(B, 0, A_AND, XR(XAX), 0x7FFF);
    if (nan) { x_alu_ri(B, 0, A_CMP, XR(XAX), 0x7C00); *nan = x_jcc32(B, CC_A); }
    x_alu_ri(B, 0, A_CMP, XR(XAX), 0x400);
    a64_u8 *jsub = x_jcc32(B, CC_B);
    x_alu_ri(B, 0, A_CMP, XR(XAX), 0x7C00);
    a64_u8 *jinf = x_jcc32(B, CC_AE);
    a64_u8 *jfim[3];
    for (int k = 0; k < 2; k++) {                   /* k = 0: normal; k = 1: inf/NaN */
        if (k && !t->b.ovf) x_patch32(jinf, t->b.p);
        if (dbl) {
            x_shift_ri(B, 1, S_SHL, XAX, 42);
            x_mov_ri(B, XCX, (a64_u64)(k ? 2016 : 1008) << 52);
            x_alu_rr(B, 1, A_ADD, XAX, XCX);
        } else {
            x_shift_ri(B, 0, S_SHL, XAX, 13);
            x_alu_ri(B, 0, A_ADD, XR(XAX), k ? 0x70000000 : 0x38000000);
        }
        jfim[k] = x_jmp32(B);
    }
    if (!t->b.ovf) x_patch32(jsub, t->b.p);
    x_test_rr(B, 0, XAX, XAX);
    jfim[2] = x_jcc32(B, CC_E);                     /* zero: rax = 0 */
    xop2(B, dbl ? XF_F2 : XF_F3, 0x2A, 7, XR(XAX)); /* cvtsi2ss/sd da mantissa (1..1023): exato */
    x_mov_ri(B, XCX, dbl ? 0x3E70000000000000ull : 0x33800000ull);   /* 2^-24 */
    xop2(B, XF_66 | XF_W, 0x6E, 6, XR(XCX));
    xop2(B, dbl ? XF_F2 : XF_F3, 0x59, 7, XR(6));   /* exato e normal */
    if (dbl) xop2(B, XF_66 | XF_W, 0x7E, 7, XR(XAX));
    else x_movd_st(B, XR(XAX), 7);                  /* só os 32 bits: o resto do xmm7 é lixo */
    if (!t->b.ovf) for (int k = 0; k < 3; k++) x_patch32(jfim[k], t->b.p);
    x_alu_rr(B, 1, A_OR, XAX, XDX);
}
static void fcmp_core(T *t, int ty, int n, int m, int zero) {   /* ty: 0 S, 1 D, 3 H (convertido para S: exato) */
    int dbl = ty == 1;
    if (ty == 3 && !jit_g.f16c) { h2f_int(t, n, 0, NULL); x_movd_ld(B, 0, XR(XAX)); }
    else if (ty == 3) { x_movzx16(B, XAX, VO(n)); x_movd_ld(B, 0, XR(XAX)); vcvtph2ps_r(t, 0, 0); }
    else if (dbl) x_movq_ld(B, 0, VO(n)); else x_movd_ld(B, 0, VO(n));
    if (zero) s_zero(t, 1);
    else if (ty == 3 && !jit_g.f16c) { h2f_int(t, m, 0, NULL); x_movd_ld(B, 1, XR(XAX)); }
    else if (ty == 3) { x_movzx16(B, XAX, VO(m)); x_movd_ld(B, 1, XR(XAX)); vcvtph2ps_r(t, 1, 1); }
    else if (dbl) x_movq_ld(B, 1, VO(m)); else x_movd_ld(B, 1, VO(m));
    xop2(B, dbl ? XF_66 : 0, 0x2E, 0, XR(1));      /* ucomisd/ucomiss xmm0, xmm1 */
    slow_if(t, CC_P);
    x_setcc(B, CC_B, XAX);                          /* al = menor */
    x_setcc(B, CC_E, XCX);                          /* cl = igual */
    x_movzx8(B, XAX, XR(XAX));
    x_movzx8(B, XCX, XR(XCX));
    x_mov_rr(B, 0, XDX, XAX);
    x_shift_ri(B, 0, S_SHL, XAX, 7);                /* N = menor */
    x_alu_ri(B, 0, A_XOR, XR(XDX), 1);              /* C = !menor */
    x_alu_rr(B, 0, A_OR, XAX, XDX);
    x_shift_ri(B, 0, S_SHL, XCX, 6);                /* Z = igual */
    x_alu_rr(B, 0, A_OR, XAX, XCX);
    x_alu_ri(B, 0, A_OR, XR(XAX), 2);
    x_shift_ri(B, 0, S_SHL, XAX, 8);
    x_mov16_mr(B, XM(RCPU, OFF_FLAGS), XAX);
}
static int s_fcmp(T *t, a64_u32 w) {
    int type = (int)BITS(w, 23, 22), n = (int)BITS(w, 9, 5), m = (int)BITS(w, 20, 16);
    if (BITS(w, 31, 29) != 0) return 0;
    if ((w & 0xFF200C00) == 0x1E200C00) {          /* FCSEL: seleção de bits, sem exceção */
        if (type == 2) return 0;
        int d = (int)(w & 31);
        fl_need(t);
        int cc = fl_cc(t, (int)BITS(w, 15, 12));
        int sz = type == 1 ? 3 : type == 0 ? 2 : 1;
        xo vn = VO(n), vm = VO(m);
        if (sz == 1) { x_movzx16(B, XCX, vn); x_movzx16(B, XDX, vm); }
        else { x_mov_rm(B, sz == 3, XCX, vn); x_mov_rm(B, sz == 3, XDX, vm); }
        if (cc < 0) x_mov_rr(B, 1, XDX, XCX); else x_cmov(B, 1, cc, XDX, XR(XCX));
        x_mov_rr(B, 1, XAX, XDX);
        s_wsc_rax(t, d);
        return 1;
    }
    if (type == 2) return 0;                        /* half: F16C ou h2f_int */
    a64_u32 fzb = type == 3 ? (1u << 19) : (1u << 24);    /* FZ16 / FZ: denormais viram zero → interp */
    if ((w & 0xFF203C00) == 0x1E202000) {          /* FCMP / FCMPE */
        if (BITS(w, 15, 14) || (w & 7)) return 0;
        fl_clobber(t);
        x_test_ri(B, 0, XM(RCPU, OFF_FPCR), fzb);  /* FZ (FZ16): denormais viram zero → interp */
        slow_if(t, CC_NE);
        fcmp_core(t, type, n, m, (int)BIT(w, 3));
        t->fe = 0; t->fm = 1;
        return 1;
    }
    if ((w & 0xFF200C00) == 0x1E200400) {          /* FCCMP / FCCMPE */
        int cond = (int)BITS(w, 15, 12);
        fl_need(t);
        int cc = fl_cc(t, cond);
        a64_u8 *jt = NULL, *jd = NULL;
        if (cc >= 0) {
            jt = x_jcc32(B, cc);
            x_mov16_mi(B, XM(RCPU, OFF_FLAGS), jit_nzcv_to_x86((w & 15) << 28));
            jd = x_jmp32(B);
            if (!t->b.ovf) x_patch32(jt, t->b.p);
        }
        /* condição verdadeira: estado do caminho lento = flags de antes, ainda no EFLAGS → salvar */
        x_lahf(B); x_setcc(B, CC_O, XAX);
        if (t->fe == 2) xe8(B, 0x80), xe8(B, 0xF4), xe8(B, 0x01);   /* xor ah, 1: modo SUB → C */
        x_mov16_mr(B, XM(RCPU, OFF_FLAGS), XAX);
        t->fe = 0; t->fm = 1;                       /* o test abaixo destrói o EFLAGS */
        x_test_ri(B, 0, XM(RCPU, OFF_FPCR), fzb);
        slow_if(t, CC_NE);
        fcmp_core(t, type, n, m, 0);
        if (jd && !t->b.ovf) x_patch32(jd, t->b.p);
        t->fe = 0; t->fm = 1;
        return 1;
    }
    return 0;
}

/* conversões FP ↔ inteiro (FCVTZS/FCVTZU/SCVTF/UCVTF, registrador geral) e FCVT S ↔ D */
static void ixc_if_pe(T *t) {                       /* stmxcsr já feito em [rsp] */
    x_test8_mi(B, XM(XSP, 0), 0x20);
    a64_u8 *j = x_jcc8(B, CC_E);
    x_alu_ri(B, 0, A_OR, XM(RCPU, OFF_FPSR), 0x10);
    x_patch8(j, t->b.p);
}
static int s_cvt(T *t, a64_u32 w) {
    int type = (int)BITS(w, 23, 22), n = (int)BITS(w, 9, 5), d = (int)(w & 31);
    if (BIT(w, 29) || type == 2) return 0;
    if ((w & 0xFF3E7C00) == 0x1E224000 && (type == 3 || BITS(w, 16, 15) == 3)) {   /* FCVT com half */
        int to = (int)BITS(w, 16, 15);
        if (to == type || to == 2 || (type == 1 && to == 3)) return 0;   /* D → H: dois arredondamentos */
        if (!jit_g.f16c && type != 3) return 0;     /* S → H arredonda: só com F16C */
        fl_clobber(t);
        mx_clean(t);
        if (type == 3 && !jit_g.f16c) {             /* H → S/D sem F16C: inteiros (h2f_int); NaN, FZ16 e AHP → interp */
            x_test_ri(B, 0, XM(RCPU, OFF_FPCR), (1u << 19) | (1u << 26));
            slow_if(t, CC_NE);
            a64_u8 *jnan;
            h2f_int(t, n, to == 1, &jnan);
            a64_u8 *jok = x_jmp32(B);
            if (!t->b.ovf) x_patch32(jnan, t->b.p);
            emit_slow_interp(t);                    /* sai do bloco */
            if (!t->b.ovf) x_patch32(jok, t->b.p);
            s_wsc_rax(t, d);
            return 1;
        }
        if (type == 3) {                            /* H → S/D: exato; NaN, FZ16 e AHP → interp */
            x_test_ri(B, 0, XM(RCPU, OFF_FPCR), (1u << 19) | (1u << 26));
            slow_if(t, CC_NE);
            x_movzx16(B, XAX, VO(n));
            x_mov_rr(B, 0, XCX, XAX);
            x_alu_ri(B, 0, A_AND, XR(XCX), 0x7FFF);
            x_alu_ri(B, 0, A_CMP, XR(XCX), 0x7C00);
            slow_if(t, CC_A);
            x_movd_ld(B, 0, XR(XAX));
            vcvtph2ps_r(t, 0, 0);
            if (to == 1) xop2(B, XF_F3, 0x5A, 0, XR(0));   /* cvtss2sd: exato */
            s_st(t, d, 0, 0);
            if (to == 0) x_mov_mi(B, 0, VOE(d, 4), 0);
            return 1;
        }
        /* S → H: um arredondamento (RN); FZ, FZ16, AHP → interp; só PE; resultado normal e finito */
        x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 0x01C00000 | (1u << 19) | (1u << 26));
        slow_if(t, CC_NE);
        x_movd_ld(B, 1, VO(n));
        vcvtps2ph_r(t, 0, 1);
        xop2(B, 0, 0xAE, 3, XM(XSP, 0));
        x_test8_mi(B, XM(XSP, 0), 0x1F);
        slow_if(t, CC_NE);
        x_movd_st(B, XR(XAX), 0);
        x_movzx16(B, XAX, XR(XAX));
        x_movd_ld(B, 0, XR(XAX));
        s_lanecheck16(t, 0);
        ixc_if_pe(t);
        x_movd_st(B, XR(XAX), 0);
        s_wsc_rax(t, d);
        return 1;
    }
    if (type > 1) return 0;
    int dbl = type == 1;
    if ((w & 0x7F20FC00) == 0x1E200000) {
        int sf = (int)BIT(w, 31), rmode = (int)BITS(w, 20, 19), opc = (int)BITS(w, 18, 16);
        if (opc <= 1 || ((opc == 4 || opc == 5) && rmode == 0)) /* FCVTN/P/M/Z e FCVTA, com e sem sinal */
            return s_fcvt_gpr(t, dbl, sf, rmode, opc, n, d, 0);
        if (rmode == 0 && (opc == 2 || opc == 3)) { /* SCVTF / UCVTF */
            int u = opc == 3;
            fl_clobber(t);
            int hn = rx(t, n);
            x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 3u << 22);   /* só RN (o resultado nunca é denormal) */
            slow_if(t, CC_NE);
            if (!sf) { if (u) x_mov_rr(B, 0, XAX, hn); else x_movsxd(B, XAX, XR(hn)); }
            else x_mov_rr(B, 1, XAX, hn);
            mx_clean(t);
            s_zero(t, 0);
            s_cvtsi_rax(t, dbl, u && sf);          /* u64 com bit 63: ((n>>1)|(n&1))*2 */
            xop2(B, 0, 0xAE, 3, XM(XSP, 0));
            ixc_if_pe(t);
            x_movdqu_st(B, VO(d), 0);
            return 1;
        }
        return 0;
    }
    if ((w & 0x7F200000) == 0x1E000000) {          /* ponto fixo ↔ registrador geral (#fbits = 64 - scale) */
        int sf = (int)BIT(w, 31), ro = (int)BITS(w, 20, 16), scale = (int)BITS(w, 15, 10), fbits = 64 - scale;
        if (!sf && scale < 32) return 0;            /* não alocada: o interpretador dá UDF */
        if (ro == 0x18 || ro == 0x19)               /* FCVTZS / FCVTZU */
            return s_fcvt_gpr(t, dbl, sf, 3, ro & 1, n, d, fbits);
        if (ro != 2 && ro != 3) return 0;
        /* SCVTF / UCVTF: o inteiro arredondado vezes 2^-fbits é exato (|r| >= 2^-64 é normal em S e D),
         * então o arredondamento e o PE são os da conversão do inteiro, como no FixedToFP do ARM */
        int u = ro == 3;
        fl_clobber(t);
        int hn = rx(t, n);
        x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 3u << 22);   /* só RN */
        slow_if(t, CC_NE);
        if (!sf) { if (u) x_mov_rr(B, 0, XAX, hn); else x_movsxd(B, XAX, XR(hn)); }
        else x_mov_rr(B, 1, XAX, hn);
        mx_clean(t);
        s_zero(t, 0);
        s_cvtsi_rax(t, dbl, u && sf);
        x_mov_ri(B, XAX, dbl ? (a64_u64)(1023 - fbits) << 52 : (a64_u64)(127 - fbits) << 23);
        if (dbl) xop2(B, XF_66 | XF_W, 0x6E, 1, XR(XAX)); else x_movd_ld(B, 1, XR(XAX));
        xop2(B, dbl ? XF_F2 : XF_F3, 0x59, 0, XR(1));   /* mulss / mulsd */
        xop2(B, 0, 0xAE, 3, XM(XSP, 0));
        ixc_if_pe(t);
        x_movdqu_st(B, VO(d), 0);
        return 1;
    }
    if ((w & 0xFF3E7C00) == 0x1E224000) {          /* FCVT (opcode 0001xx): S → D, D → S */
        int to = (int)BITS(w, 16, 15);              /* 0 S, 1 D, 3 H */
        if ((to != 0 && to != 1) || to == type) return 0;
        fl_clobber(t);
        mx_clean(t);
        if (!dbl) {                                 /* S → D: exato fora NaN; FZ muda denormal */
            x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 1u << 24);
            slow_if(t, CC_NE);
            x_mov_rm(B, 0, XAX, VO(n));
            x_mov_rr(B, 0, XCX, XAX);
            x_shift_ri(B, 0, S_SHL, XCX, 1);
            x_alu_ri(B, 0, A_CMP, XR(XCX), (int32_t)0xFF000000);
            slow_if(t, CC_A);                       /* NaN (inf passa: exato) */
            x_movd_ld(B, 0, XR(XAX));
            xop2(B, XF_F3, 0x5A, 0, XR(0));         /* cvtss2sd */
            s_st(t, d, 0, 0);
            return 1;
        }
        /* D → S: arredonda como a aritmética: RN, FZ = 0, só PE, resultado normal e finito */
        x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 0x01C00000);
        slow_if(t, CC_NE);
        x_movq_ld(B, 0, VO(n));
        xop2(B, XF_F2, 0x5A, 0, XR(0));             /* cvtsd2ss */
        xop2(B, 0, 0xAE, 3, XM(XSP, 0));
        x_test8_mi(B, XM(XSP, 0), 0x1F);
        slow_if(t, CC_NE);
        x_movd_st(B, XR(XAX), 0);
        x_mov_rr(B, 0, XCX, XAX);
        x_shift_ri(B, 0, S_SHL, XCX, 1);
        a64_u8 *jz = x_jcc32(B, CC_E);
        x_shift_ri(B, 0, S_SHR, XCX, 24);
        x_alu_ri(B, 0, A_CMP, XR(XCX), 1);
        a64_u8 *jlo = x_jcc32(B, CC_BE);
        x_alu_ri(B, 0, A_CMP, XR(XCX), 0xFF);
        a64_u8 *jhi = x_jcc32(B, CC_E);
        a64_u8 *jok = x_jmp32(B);
        if (!t->b.ovf) { x_patch32(jlo, t->b.p); x_patch32(jhi, t->b.p); }
        emit_slow_interp(t);
        if (!t->b.ovf) { x_patch32(jz, t->b.p); x_patch32(jok, t->b.p); }
        ixc_if_pe(t);
        s_wsc_es(t, d, 0);
        return 1;
    }
    return 0;
}

/* ---------------------------------------------------------------------------------------------
 * FP half (FEAT_FP16): FADD/FSUB/FMUL/FDIV escalar (H) e vetorial (4H, 8H). Converte para float
 * (vcvtph2ps, exato), opera em float e arredonda uma vez para half (vcvtps2ph, RN): como float
 * tem 24 bits >= 2*11+2, o arredondamento duplo é inócuo e o resultado é o corretamente
 * arredondado. IXC = PE da operação ou da conversão. Exige F16C, FPCR RN, FZ = FZ16 = 0, sem
 * flag além de PE e resultado (cada lane) normal e finito; senão interpretador.
 * ------------------------------------------------------------------------------------------- */
static void s_cvtsi_rax(T *t, int dbl, int uns);
static void vcvtph2ps_r(T *t, int x, int s) { xe8(B, 0xC4); xe8(B, 0xE2); xe8(B, 0x79); xe8(B, 0x13); xe8(B, 0xC0 | (x << 3) | s); }
static void vcvtps2ph_r(T *t, int x, int s) { xe8(B, 0xC4); xe8(B, 0xE3); xe8(B, 0x79); xe8(B, 0x1D); xe8(B, 0xC0 | (s << 3) | x); xe8(B, 0x00); }
/* lanes de 16 bits de xmm0: minúsculas (expoente <= 1, não zero) ou expoente máximo → lento */
static void s_lanecheck16(T *t, int q) {
    x_movdqa_ld(B, 1, XR(0));
    xop2(B, XF_66, 0x71, 6, XR(1)); xe8(B, 1);      /* psllw 1: sem sinal */
    s_zero(t, 2);
    x_movdqa_ld(B, 3, XR(1));
    s_op(t, 0x75, 3, 2);                            /* lane zero */
    xop2(B, XF_66, 0x71, 2, XR(1)); xe8(B, 11);     /* psrlw 11: expoente */
    s_const(t, 2, 0x0002000200020002ull);
    s_op(t, 0x65, 2, 1);                            /* 2 > e */
    s_op(t, 0xDF, 3, 2);
    s_const(t, 4, 0x001F001F001F001Full);
    s_op(t, 0x75, 4, 1);
    s_op(t, 0xEB, 3, 4);
    xop2(B, XF_66, 0xD7, XAX, XR(3));
    x_test_ri(B, 0, XR(XAX), q ? 0xFFFF : 0x00FF);
    slow_if(t, CC_NE);
}
/* op: 0x58 add, 0x5C sub, 0x59 mul, 0x5E div; lanes: 1 (escalar), 4 ou 8 */
static int s_f16x(T *t, unsigned op, int lanes, int d, int n, int m, int absr);
static int s_f16(T *t, unsigned op, int lanes, int d, int n, int m) { return s_f16x(t, op, lanes, d, n, m, 0); }
/* absr: |resultado| (FABD). Sub e mul em f32 seguidos de f32 → f16 arredondam como uma vez só
 * (24 >= 2 * 11 + 2). */
static int s_f16x(T *t, unsigned op, int lanes, int d, int n, int m, int absr) {
    if (!jit_g.f16c) return 0;
    fl_clobber(t);
    mx_clean(t);
    x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 0x01C80000);   /* RMode, FZ, FZ16 */
    slow_if(t, CC_NE);
    for (int half = 0; half < (lanes == 8 ? 2 : 1); half++) {
        int r = half ? 5 : 0;                       /* resultado parcial: xmm0 (baixo) / xmm5 (alto) */
        if (lanes == 1) { x_movzx16(B, XAX, VO(n)); x_movd_ld(B, 1, XR(XAX)); x_movzx16(B, XAX, VO(m)); x_movd_ld(B, 2, XR(XAX)); }
        else { x_movq_ld(B, 1, VOE(n, 8 * half)); x_movq_ld(B, 2, VOE(m, 8 * half)); }
        vcvtph2ps_r(t, 1, 1);
        vcvtph2ps_r(t, 2, 2);
        if (op == 0x51) xop2(B, lanes == 1 ? XF_F3 : 0, 0x51, 1, XR(1));   /* FSQRT: sqrtss/sqrtps */
        else xop2(B, lanes == 1 ? XF_F3 : 0, op, 1, XR(2));  /* escalar: addss... só a lane 0; vetor: addps... */
        vcvtps2ph_r(t, r, 1);
    }
    if (lanes == 8) s_op(t, 0x6C, 0, 5);            /* junta as duas metades */
    xop2(B, 0, 0xAE, 3, XM(XSP, 0));                /* stmxcsr */
    x_test8_mi(B, XM(XSP, 0), 0x1F);
    slow_if(t, CC_NE);
    if (lanes == 1) {                               /* só a lane 0 vale */
        x_movd_st(B, XR(XAX), 0);
        x_movzx16(B, XAX, XR(XAX));
        x_movd_ld(B, 0, XR(XAX));
    }
    s_lanecheck16(t, lanes == 8);
    if (absr) { s_const(t, 2, 0x7FFF7FFF7FFF7FFFull); s_op(t, 0xDB, 0, 2); }
    ixc_if_pe(t);
    if (lanes == 1) { x_movd_st(B, XR(XAX), 0); s_wsc_rax(t, d); }
    else s_st(t, d, 0, lanes == 8);
    return 1;
}

/* TwoSum de Knuth em RN (addsd/subsd): xu = a + b e a = (a - (xu - bb)) + (b - bb) com bb = xu - a, ou seja,
 * xu + a = a + b exatamente (sem overflow). Destrói a e b; usa xmm5 e xmm6. */
static void sd_twosum(T *t, int xa, int xb, int xu) {
    x_movdqa_ld(B, xu, XR(xa)); xop2(B, XF_F2, 0x58, xu, XR(xb));
    x_movdqa_ld(B, 5, XR(xu)); xop2(B, XF_F2, 0x5C, 5, XR(xa));
    x_movdqa_ld(B, 6, XR(xu)); xop2(B, XF_F2, 0x5C, 6, XR(5));
    xop2(B, XF_F2, 0x5C, xa, XR(6)); xop2(B, XF_F2, 0x5C, xb, XR(5)); xop2(B, XF_F2, 0x58, xa, XR(xb));
}
/* arredondamento para ímpar sem trocar o modo do MXCSR, a partir de u = RN(x) (bits em rax) e do resto exato
 * r = x - u (bits em rdx): r = 0 → u; u ímpar → u; u par → o outro vizinho de x, para o lado do resto (bits + 1 se
 * r tem o sinal de u, senão bits - 1; u nunca é zero quando r não é). Devolve ecx = 1 se x é inexato. */
static void sd_odd_rax(T *t) {
    x_mov_rr(B, 1, XCX, XDX);
    x_shift_ri(B, 1, S_SHL, XCX, 1);
    x_setcc(B, CC_NE, XCX);
    x_movzx8(B, XCX, XR(XCX));
    a64_u8 *jexato = x_jcc32(B, CC_E);                          /* flags ainda do shl */
    x_test_ri(B, 0, XR(XAX), 1);
    a64_u8 *jimpar = x_jcc32(B, CC_NE);
    x_alu_rr(B, 1, A_XOR, XDX, XAX);
    a64_u8 *jdesce = x_jcc32(B, CC_S);
    x_alu_ri(B, 1, A_ADD, XR(XAX), 1);
    a64_u8 *jpronto = x_jmp32(B);
    if (!t->b.ovf) x_patch32(jdesce, t->b.p);
    x_alu_ri(B, 1, A_SUB, XR(XAX), 1);
    if (!t->b.ovf) { x_patch32(jexato, t->b.p); x_patch32(jimpar, t->b.p); x_patch32(jpronto, t->b.p); }
}

/* FMADD/FMSUB/FNMADD/FNMSUB de S sem FMA3 no host (o -cpu Nehalem-v2 do qemu-mac.sh não tem). Em double o
 * produto de dois floats é exato (24 + 24 <= 53 bits) e não estoura nem fica subnormal; a soma em double vai
 * arredondada para ímpar e só então para float em RN. Com 53 >= 24 + 2 bits isso dá o mesmo resultado que um
 * arredondamento só (Boldo e Melquiond, "Emulation of FMA and correctly rounded sums: proved algorithms using
 * rounding to odd", 2008). O ímpar sai de RN(z + p) e do resto exato do TwoSum (sd_odd_rax), sem ldmxcsr: no
 * Rosetta trocar o modo de arredondamento duas vezes custava quase o mesmo que o interpretador. Os operandos são
 * negados antes, como no FPMulAdd do ARM, para o zero exato sair com o sinal do RN. IXC = soma inexata ou
 * conversão inexata (o float de volta em double difere). FPCR fora do padrão, IE/DE de qualquer passo, OE/UE da
 * conversão e resultado minúsculo, inf ou NaN vão ao interpretador. */
static int s_fma_s_odd(T *t, a64_u32 w, int n, int d) {
    int m = (int)BITS(w, 20, 16), a = (int)BITS(w, 14, 10);
    int nega = (int)BIT(w, 21), negp = (int)(BIT(w, 21) ^ BIT(w, 15));
    fl_clobber(t);
    x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 0x01C00000);           /* RMode != RN ou FZ */
    slow_if(t, CC_NE);
    mx_clean(t);
    x_mov_rm(B, 0, XAX, VO(n));
    if (negp) x_alu_ri(B, 0, A_XOR, XR(XAX), (int32_t)0x80000000);
    x_movd_ld(B, 1, XR(XAX));
    xop2(B, XF_F3, 0x5A, 1, XR(1));                             /* cvtss2sd: exato */
    x_movd_ld(B, 2, VO(m));
    xop2(B, XF_F3, 0x5A, 2, XR(2));
    xop2(B, XF_F2, 0x59, 1, XR(2));                             /* mulsd: exato */
    x_mov_rm(B, 0, XAX, VO(a));
    if (nega) x_alu_ri(B, 0, A_XOR, XR(XAX), (int32_t)0x80000000);
    x_movd_ld(B, 0, XR(XAX));
    xop2(B, XF_F3, 0x5A, 0, XR(0));
    sd_twosum(t, 0, 1, 2);                                      /* xmm2 = RN(z + p), xmm0 = resto */
    xop2(B, XF_66 | XF_W, 0x7E, 2, XR(XAX));
    xop2(B, XF_66 | XF_W, 0x7E, 0, XR(XDX));
    sd_odd_rax(t);                                              /* rax = soma arredondada para ímpar, ecx = inexata */
    xop2(B, XF_66 | XF_W, 0x6E, 3, XR(XAX));
    xop2(B, XF_F2, 0x5A, 4, XR(3));                             /* cvtsd2ss em RN */
    xop2(B, 0, 0xAE, 3, XM(XSP, 0));
    x_test8_mi(B, XM(XSP, 0), 0x1F);                            /* inf - inf, SNaN, denormal, OE/UE */
    slow_if(t, CC_NE);
    xop2(B, XF_F3, 0x5A, 5, XR(4));                             /* de volta a double: exato */
    xop2(B, XF_66 | XF_W, 0x7E, 5, XR(XDX));
    x_alu_rr(B, 1, A_CMP, XDX, XAX);
    x_setcc(B, CC_NE, XDX);
    x_movzx8(B, XDX, XR(XDX));
    x_alu_rr(B, 0, A_OR, XCX, XDX);                             /* ecx = IXC */
    x_movd_st(B, XR(XAX), 4);
    x_mov_rr(B, 0, XDX, XAX);
    x_shift_ri(B, 0, S_SHL, XDX, 1);                            /* tira o sinal; zero → rápido */
    a64_u8 *jz = x_jcc32(B, CC_E);
    x_shift_ri(B, 0, S_SHR, XDX, 24);
    x_alu_ri(B, 0, A_CMP, XR(XDX), 1);
    a64_u8 *jlo = x_jcc32(B, CC_BE);
    x_alu_ri(B, 0, A_CMP, XR(XDX), 0xFF);
    a64_u8 *jhi = x_jcc32(B, CC_E);
    a64_u8 *jok = x_jmp32(B);
    if (!t->b.ovf) { x_patch32(jlo, t->b.p); x_patch32(jhi, t->b.p); }
    emit_slow_interp(t);
    if (!t->b.ovf) { x_patch32(jz, t->b.p); x_patch32(jok, t->b.p); }
    x_shift_ri(B, 0, S_SHL, XCX, 4);                            /* IXC = 0x10 */
    x_alu_mr(B, 0, A_OR, XM(RCPU, OFF_FPSR), XCX);
    s_wsc_es(t, d, 0);
    return 1;
}

/* FMADD/FMSUB/FNMADD/FNMSUB de D sem FMA3 no host. Algoritmo de Boldo e Melquiond (o mesmo artigo do de S):
 *   (p, e)   = produto exato x*y (Dekker com a divisão de Veltkamp, C = 2^27 + 1), x*y = p + e;
 *   (s, tl)  = soma exata z + p (TwoSum de Knuth), z + p = s + tl;
 *   v        = tl + e em arredondamento para ímpar;
 *   resultado = RN(s + v), igual a um arredondamento só de x*y + z (p = 53 >= 5, sem underflow nem overflow).
 * Tudo em RN, sem ldmxcsr (trocar o modo custa mais que a conta no Rosetta): o ímpar sai de RN(tl + e) e do resto
 * exato dele (outro TwoSum), e a inexatidão da soma final também vem do resto de um TwoSum, não do PE.
 * x = ±n, y = m, z = ±a negados antes, como no FPMulAdd do ARM. Só vai pelo caminho rápido com n e m normais,
 * expoentes (sem viés) de n e m até 995 (C*x não estoura), soma dos dois entre -970 (o erro do produto fica na
 * grade de 2^-1074, sem underflow) e 1020, e o de a até 1021 (z + p não estoura); qualquer soma inexata de
 * valores nessa grade tem módulo >= 2^-1021, então o ímpar nunca cai em subnormal. FPCR fora do padrão, flag do
 * x86 além de PE, resultado minúsculo, inf ou NaN e o caso raro "v inexato e soma final exata" (o IXC não seria
 * certo) vão ao interpretador. IXC = resto da soma final diferente de zero. Conferido contra o fma() do Apple M5 em 50 milhões
 * de casos (inclusive somas no meio de dois doubles mais um resto de 2^-104), teste em tools/a64tests/jit_fmad.c. */
static int s_fma_d_odd(T *t, a64_u32 w, int n, int d) {
    int m = (int)BITS(w, 20, 16), a = (int)BITS(w, 14, 10);
    int nega = (int)BIT(w, 21), negp = (int)(BIT(w, 21) ^ BIT(w, 15));
    a64_u8 *lento[16];
    int nl = 0;
    fl_clobber(t);
    x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 0x01C00000);           /* RMode != RN ou FZ */
    slow_if(t, CC_NE);
    x_mov_rm(B, 1, XAX, VO(n));                                 /* faixas dos expoentes com viés */
    x_mov_rr(B, 1, XCX, XAX);
    x_shift_ri(B, 1, S_SHR, XCX, 52);
    x_alu_ri(B, 0, A_AND, XR(XCX), 0x7FF);
    x_alu_ri(B, 0, A_CMP, XR(XCX), 1);
    lento[nl++] = x_jcc32(B, CC_B);
    x_alu_ri(B, 0, A_CMP, XR(XCX), 2018);
    lento[nl++] = x_jcc32(B, CC_A);
    x_mov_rm(B, 1, XDX, VO(m));
    x_shift_ri(B, 1, S_SHR, XDX, 52);
    x_alu_ri(B, 0, A_AND, XR(XDX), 0x7FF);
    x_alu_ri(B, 0, A_CMP, XR(XDX), 1);
    lento[nl++] = x_jcc32(B, CC_B);
    x_alu_ri(B, 0, A_CMP, XR(XDX), 2018);
    lento[nl++] = x_jcc32(B, CC_A);
    x_alu_rr(B, 0, A_ADD, XCX, XDX);
    x_alu_ri(B, 0, A_CMP, XR(XCX), 1076);
    lento[nl++] = x_jcc32(B, CC_B);
    x_alu_ri(B, 0, A_CMP, XR(XCX), 3066);
    lento[nl++] = x_jcc32(B, CC_A);
    x_mov_rm(B, 1, XDX, VO(a));
    x_shift_ri(B, 1, S_SHR, XDX, 52);
    x_alu_ri(B, 0, A_AND, XR(XDX), 0x7FF);
    x_alu_ri(B, 0, A_CMP, XR(XDX), 2044);
    lento[nl++] = x_jcc32(B, CC_A);
    x_mov_ri(B, XCX, 0x8000000000000000ull);
    if (negp) x_alu_rr(B, 1, A_XOR, XAX, XCX);
    xop2(B, XF_66 | XF_W, 0x6E, 1, XR(XAX));                    /* xmm1 = x */
    x_movq_ld(B, 2, VO(m));                                     /* xmm2 = y */
    x_mov_rm(B, 1, XAX, VO(a));
    if (nega) x_alu_rr(B, 1, A_XOR, XAX, XCX);
    xop2(B, XF_66 | XF_W, 0x6E, 3, XR(XAX));                    /* xmm3 = z */
    mx_clean(t);                                                /* RN; IE..UE limpas (PE pode sobrar) */
    x_movdqa_ld(B, 0, XR(1));
    xop2(B, XF_F2, 0x59, 0, XR(2));                             /* xmm0 = p = x*y */
    x_mov_ri(B, XAX, 0x41A0000002000000ull);                    /* 2^27 + 1 */
    for (int k = 0; k < 2; k++) {                               /* x → (xmm4, xmm5), y → (xmm6, xmm7) */
        int src = k ? 2 : 1, hi = k ? 6 : 4, lo = k ? 7 : 5;
        xop2(B, XF_66 | XF_W, 0x6E, hi, XR(XAX));
        xop2(B, XF_F2, 0x59, hi, XR(src));                      /* g = C*src */
        x_movdqa_ld(B, lo, XR(hi));
        xop2(B, XF_F2, 0x5C, lo, XR(src));                      /* g - src */
        xop2(B, XF_F2, 0x5C, hi, XR(lo));                       /* hi = g - (g - src) */
        x_movdqa_ld(B, lo, XR(src));
        xop2(B, XF_F2, 0x5C, lo, XR(hi));                       /* lo = src - hi */
    }
    x_movdqa_ld(B, 1, XR(4));
    xop2(B, XF_F2, 0x59, 1, XR(6));                             /* xh*yh */
    xop2(B, XF_F2, 0x5C, 1, XR(0));                             /* - p */
    x_movdqa_ld(B, 2, XR(4));
    xop2(B, XF_F2, 0x59, 2, XR(7));
    xop2(B, XF_F2, 0x58, 1, XR(2));                             /* + xh*yl */
    x_movdqa_ld(B, 2, XR(5));
    xop2(B, XF_F2, 0x59, 2, XR(6));
    xop2(B, XF_F2, 0x58, 1, XR(2));                             /* + xl*yh */
    xop2(B, XF_F2, 0x59, 5, XR(7));
    xop2(B, XF_F2, 0x58, 1, XR(5));                             /* xmm1 = e (+ xl*yl) */
    sd_twosum(t, 3, 0, 2);                                      /* xmm2 = s = z + p, xmm3 = tl */
    sd_twosum(t, 3, 1, 4);                                      /* xmm4 = u = RN(tl + e), xmm3 = resto */
    xop2(B, XF_66 | XF_W, 0x7E, 4, XR(XAX));
    xop2(B, XF_66 | XF_W, 0x7E, 3, XR(XDX));
    sd_odd_rax(t);                                              /* rax = v = tl + e arredondado para ímpar, ecx = inexato */
    xop2(B, XF_66 | XF_W, 0x6E, 4, XR(XAX));                    /* xmm4 = v */
    sd_twosum(t, 2, 4, 0);                                      /* xmm0 = resultado = RN(s + v), xmm2 = erro */
    xop2(B, 0, 0xAE, 3, XM(XSP, 0));                            /* stmxcsr: IE DE ZE OE UE de qualquer passo */
    x_test8_mi(B, XM(XSP, 0), 0x1F);
    lento[nl++] = x_jcc32(B, CC_NE);
    xop2(B, XF_66 | XF_W, 0x7E, 2, XR(XDX));
    x_shift_ri(B, 1, S_SHL, XDX, 1);
    x_setcc(B, CC_NE, XDX);
    x_movzx8(B, XDX, XR(XDX));                                  /* edx = soma final inexata */
    x_alu_rr(B, 0, A_CMP, XCX, XDX);
    lento[nl++] = x_jcc32(B, CC_A);                             /* v inexato e soma exata */
    xop2(B, XF_66 | XF_W, 0x7E, 0, XR(XAX));
    x_mov_rr(B, 1, XCX, XAX);
    x_shift_ri(B, 1, S_SHL, XCX, 1);                            /* tira o sinal; zero → rápido */
    a64_u8 *jz = x_jcc32(B, CC_E);
    x_shift_ri(B, 1, S_SHR, XCX, 53);
    x_alu_ri(B, 0, A_CMP, XR(XCX), 1);
    lento[nl++] = x_jcc32(B, CC_BE);
    x_alu_ri(B, 0, A_CMP, XR(XCX), 0x7FF);
    lento[nl++] = x_jcc32(B, CC_E);
    a64_u8 *jok = x_jmp32(B);
    if (!t->b.ovf) for (int k = 0; k < nl; k++) x_patch32(lento[k], t->b.p);
    emit_slow_interp(t);                                        /* sai do bloco: não volta aqui */
    if (!t->b.ovf) { x_patch32(jz, t->b.p); x_patch32(jok, t->b.p); }
    x_shift_ri(B, 0, S_SHL, XDX, 4);                            /* IXC = 0x10 */
    x_alu_mr(B, 0, A_OR, XM(RCPU, OFF_FPSR), XDX);
    s_wsc_es(t, d, 1);
    return 1;
}

/* absr: |resultado| (FABD escalar chega aqui como o FSUB equivalente) */
static int s_fp_x(T *t, a64_u32 w, int absr);
static int s_fp(T *t, a64_u32 w) { return s_fp_x(t, w, 0); }
static int s_fp_x(T *t, a64_u32 w, int absr) {
    int type = (int)BITS(w, 23, 22), n = (int)BITS(w, 9, 5), d = (int)(w & 31);
    if (BITS(w, 31, 29) != 0) return 0;             /* M = 0, S = 0 */
    if ((w & 0xFF201FE0) == 0x1E201000) {           /* FMOV (imediato) */
        int es = type == 0 ? 4 : type == 1 ? 8 : type == 3 ? 2 : 0;
        if (!es) return 0;
        x_mov_ri(B, XAX, a64_fp_expand_imm8((a64_u8)BITS(w, 20, 13), es));
        s_wsc_rax(t, d);
        return 1;
    }
    if ((w & 0xFFFFFC00) == 0x1EE1C000) return s_f16(t, 0x51, 1, d, n, n);   /* FSQRT de half */
    if (type == 3 && (w & 0xFF200C00) == 0x1E200800) {    /* FADD/FSUB/FMUL/FDIV de half */
        static const unsigned hop[4] = { 0x59, 0x5E, 0x58, 0x5C };
        unsigned o = BITS(w, 15, 12);
        return o < 4 ? s_f16(t, hop[o], 1, d, n, (int)BITS(w, 20, 16)) : 0;
    }
    if (type > 1) return 0;                         /* half: interpretador */
    int dbl = type == 1;
    int sqrt = 0, neg = 0, fma = 0;
    unsigned op;
    if ((w & 0xFF207C00) == 0x1E204000) {           /* 1 fonte: FABS / FNEG / FSQRT */
        unsigned opc = BITS(w, 20, 15);
        if (opc >= 8 && opc <= 12) return s_frint_sc(t, dbl, (int)opc, n, d);   /* FRINTN/P/M/Z/A */
        if (opc == 14 || opc == 15) return s_frint_sc(t, dbl, (int)opc, n, d);  /* FRINTX / FRINTI */
        if (opc == 1 || opc == 2) {                 /* FABS / FNEG: só o bit de sinal, sem exceção */
            fl_clobber(t);
            x_mov_rm(B, dbl, XAX, VO(n));
            if (dbl) { x_mov_ri(B, XCX, opc == 1 ? 0x7FFFFFFFFFFFFFFFull : 0x8000000000000000ull); x_alu_rr(B, 1, opc == 1 ? A_AND : A_XOR, XAX, XCX); }
            else x_alu_ri(B, 0, opc == 1 ? A_AND : A_XOR, XR(XAX), opc == 1 ? 0x7FFFFFFF : (int32_t)0x80000000);
            s_wsc_es(t, d, dbl);
            return 1;
        }
        if (opc != 3) return 0;
        sqrt = 1; op = 0x51;
    } else if ((w & 0xFF200C00) == 0x1E200800) {    /* 2 fontes */
        switch (BITS(w, 15, 12)) {
        case 0: op = 0x59; break;                   /* FMUL */
        case 1: op = 0x5E; break;                   /* FDIV */
        case 2: op = 0x58; break;                   /* FADD */
        case 3: op = 0x5C; break;                   /* FSUB */
        case 4: case 5: case 6: case 7:             /* FMAX FMIN FMAXNM FMINNM */
            return s_fminmax(t, dbl, (int)BITS(w, 15, 12), n, (int)BITS(w, 20, 16), d);
        case 8: op = 0x59; neg = 1; break;          /* FNMUL = -(n*m) */
        default: return 0;
        }
    } else if ((w & 0xFF000000) == 0x1F000000) {   /* FMADD FMSUB FNMADD FNMSUB (FMA3) */
        if (!jit_g.fma) return dbl ? s_fma_d_odd(t, w, n, d) : s_fma_s_odd(t, w, n, d);
        /* vfmadd231 / vfnmadd231 / vfnmsub231 / vfmsub231: a+nm, a-nm, -a-nm, -a+nm (mesmo valor
         * exato que negar os operandos antes, como o ARM faz) */
        static const unsigned fop[4] = { 0xB9, 0xBD, 0xBF, 0xBB };
        op = fop[(BIT(w, 21) << 1) | BIT(w, 15)];
        fma = 1;
    } else return 0;
    int m = (int)BITS(w, 20, 16);
    int pf = dbl ? XF_F2 : XF_F3;
    fl_clobber(t);
    mx_clean(t);
    x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 0x01C00000);           /* RMode != RN ou FZ */
    slow_if(t, CC_NE);
    if (fma) {
        int ra = (int)BITS(w, 14, 10);
        if (dbl) { x_movq_ld(B, 0, VO(ra)); x_movq_ld(B, 1, VO(n)); }
        else { x_movd_ld(B, 0, VO(ra)); x_movd_ld(B, 1, VO(n)); }
        vex_fma_m(t, op, dbl, 0, 1, OFF_V(m));
    } else {
        if (dbl) x_movq_ld(B, 0, VO(n)); else x_movd_ld(B, 0, VO(n));
        if (sqrt) xop2(B, pf, op, 0, XR(0));
        else xop2(B, pf, op, 0, VO(m));             /* operando de memória: 32/64 bits baixos */
    }
    xop2(B, 0, 0xAE, 3, XM(XSP, 0));                /* stmxcsr [rsp] */
    x_test8_mi(B, XM(XSP, 0), 0x1F);                /* IE DE ZE OE UE */
    slow_if(t, CC_NE);
    if (dbl) xop2(B, XF_66 | XF_W, 0x7E, 0, XR(XAX)); else x_movd_st(B, XR(XAX), 0);
    /* expoente: 0 (com mantissa) ou 1 → minúsculo; máximo → inf/NaN */
    x_mov_rr(B, dbl, XCX, XAX);
    x_shift_ri(B, dbl, S_SHL, XCX, 1);              /* tira o sinal; zero → rápido */
    a64_u8 *jz = x_jcc32(B, CC_E);
    x_shift_ri(B, dbl, S_SHR, XCX, dbl ? 53 : 24);
    x_alu_ri(B, 0, A_CMP, XR(XCX), 1);
    a64_u8 *jlo = x_jcc32(B, CC_BE);
    x_alu_ri(B, 0, A_CMP, XR(XCX), dbl ? 0x7FF : 0xFF);
    a64_u8 *jhi = x_jcc32(B, CC_E);
    a64_u8 *jok = x_jmp32(B);
    if (!t->b.ovf) { x_patch32(jlo, t->b.p); x_patch32(jhi, t->b.p); }
    emit_slow_interp(t);
    if (!t->b.ovf) { x_patch32(jz, t->b.p); x_patch32(jok, t->b.p); }
    x_test8_mi(B, XM(XSP, 0), 0x20);                /* PE → IXC */
    a64_u8 *jnp = x_jcc8(B, CC_E);
    x_alu_ri(B, 0, A_OR, XM(RCPU, OFF_FPSR), 0x10);
    x_patch8(jnp, t->b.p);
    if (neg) {
        if (dbl) { x_mov_ri(B, XCX, 0x8000000000000000ull); x_alu_rr(B, 1, A_XOR, XAX, XCX); }
        else x_alu_ri(B, 0, A_XOR, XR(XAX), (int32_t)0x80000000);
    }
    if (absr) {
        if (dbl) { x_mov_ri(B, XCX, 0x7FFFFFFFFFFFFFFFull); x_alu_rr(B, 1, A_AND, XAX, XCX); }
        else x_alu_ri(B, 0, A_AND, XR(XAX), 0x7FFFFFFF);
    }
    s_wsc_es(t, d, dbl);
    return 1;
}

/* FP vetorial (4S, 2S, 2D): FADD FSUB FMUL FDIV FMLA FMLS, mesmo critério do escalar, lane a lane:
 * FPCR = RN e FZ = 0; nenhuma flag do x86 além de PE; toda lane do resultado normal e finita (ou
 * zero). Senão a instrução inteira vai ao interpretador. Usa xmm0..xmm4. */
static void vex_fma_pm(T *t, unsigned op, int dbl, int x, int v, int32_t disp) {   /* empacotado, L = 0 */
    vex_fma_m(t, op, dbl, x, v, disp);
}
/* resultado em xmm0: alguma lane minúscula (expoente <= 1, não zero), infinita ou NaN → lento */
static void s_lanecheck(T *t, int dbl, int q) {
    x_movdqa_ld(B, 1, XR(0));
    if (!dbl) {
        xop2(B, XF_66, 0x72, 6, XR(1)); xe8(B, 1);              /* pslld 1: sem sinal */
        s_zero(t, 2);
        x_movdqa_ld(B, 3, XR(1));
        s_op(t, 0x76, 3, 2);                                    /* xmm3 = lane zero */
        xop2(B, XF_66, 0x72, 2, XR(1)); xe8(B, 24);             /* psrld 24: expoente */
        s_const(t, 2, 0x0000000200000002ull);
        s_op(t, 0x66, 2, 1);                                    /* xmm2 = 2 > e */
        s_op(t, 0xDF, 3, 2);                                    /* xmm3 = ~zero & (e <= 1) */
        s_const(t, 4, 0x000000FF000000FFull);
        s_op(t, 0x76, 4, 1);                                    /* xmm4 = e == 0xFF */
    } else {
        xop2(B, XF_66, 0x73, 6, XR(1)); xe8(B, 1);              /* psllq 1 */
        s_zero(t, 2);
        x_movdqa_ld(B, 3, XR(1));
        s_op(t, 0x76, 3, 2);                                    /* dwords zero */
        xop2(B, XF_66, 0x70, 2, XR(3)); xe8(B, 0xB1);           /* pshufd: troca os dwords do qword */
        s_op(t, 0xDB, 3, 2);                                    /* xmm3 = qword zero */
        xop2(B, XF_66, 0x73, 2, XR(1)); xe8(B, 53);             /* psrlq 53: expoente no dword baixo */
        s_const(t, 2, 0x0000000000000002ull);
        s_op(t, 0x66, 2, 1);                                    /* 2 > e (vale no dword baixo) */
        s_op(t, 0xDF, 3, 2);
        s_const(t, 4, 0x00000000000007FFull);
        s_op(t, 0x76, 4, 1);
    }
    s_op(t, 0xEB, 3, 4);
    xop2(B, XF_66, 0xD7, XAX, XR(3));                           /* pmovmskb eax, xmm3 */
    x_test_ri(B, 0, XR(XAX), dbl ? 0x0F0F : (q ? 0xFFFF : 0x00FF));
    slow_if(t, CC_NE);
}
/* FMA3 empacotado com operandos em registrador: x = op(x, v, r) (todos < 8) */
static void vex_fma_r(T *t, unsigned op, int dbl, int x, int v, int r) {
    xe8(B, 0xC4); xe8(B, 0xE2);
    xe8(B, (dbl ? 0x80 : 0) | ((~v & 0xF) << 3) | 0x01);
    xe8(B, op);
    xe8(B, 0xC0 | (x << 3) | r);
}
/* núcleo do FP vetorial: x86 = opcode (58 add, 5C sub, 59 mul, 5E div; B8/BC fused), lane = -1 →
 * m vetorial, senão lane de m difundida (forma por elemento) */
static int fpv_core_x(T *t, unsigned x86, int fma, int dbl, int q, int d, int n, int m, int lane, int absr);
static int fpv_core(T *t, unsigned x86, int fma, int dbl, int q, int d, int n, int m, int lane) { return fpv_core_x(t, x86, fma, dbl, q, d, n, m, lane, 0); }
/* absr: |resultado| (FABD) */
static int fpv_core_x(T *t, unsigned x86, int fma, int dbl, int q, int d, int n, int m, int lane, int absr) {
    fl_clobber(t);
    mx_clean(t);
    x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 0x01C00000);
    slow_if(t, CC_NE);
    int xm = fma ? 2 : 1;                           /* onde fica o operando m */
    if (lane < 0) {
        if (q) s_ld(t, xm, m); else x_movq_ld(B, xm, VO(m));
        if (!q && x86 == 0x5E) { s_const2(t, 3, 0, 0x3F8000003F800000ull); s_op(t, 0xEB, xm, 3); }   /* FDIV 2S: 0 / 1 nas lanes de cima */
    }
    else if (!dbl) { xop2(B, XF_66, 0x70, xm, VO(m)); xe8(B, (a64_u8)(lane * 0x55)); }   /* pshufd: difunde */
    else { x_movq_ld(B, xm, VOE(m, 8 * lane)); s_op(t, 0x6C, xm, xm); }
    if (fma) {
        if (q) { s_ld(t, 0, d); s_ld(t, 1, n); } else { x_movq_ld(B, 0, VO(d)); x_movq_ld(B, 1, VO(n)); }
        vex_fma_r(t, x86, dbl, 0, 1, 2);
    } else {
        if (q) s_ld(t, 0, n); else x_movq_ld(B, 0, VO(n));
        xop2(B, dbl ? XF_66 : 0, x86, 0, XR(1));
    }
    xop2(B, 0, 0xAE, 3, XM(XSP, 0));                /* stmxcsr */
    x_test8_mi(B, XM(XSP, 0), 0x1F);
    slow_if(t, CC_NE);
    s_lanecheck(t, dbl, q);
    ixc_if_pe(t);
    if (absr) { s_const(t, 2, dbl ? 0x7FFFFFFFFFFFFFFFull : 0x7FFFFFFF7FFFFFFFull); s_op(t, 0xDB, 0, 2); }
    s_st(t, d, 0, q);
    return 1;
}
/* Comparações FP de S/D com resultado em máscara: kind 0 EQ, 1 GE, 2 GT (n × m), 3 LE0, 4 LT0
 * (n × 0); abs = FACGE/FACGT. NaN em alguma lane usada (IOC e o "falso" do ARM) e FPCR.FZ
 * (entrada subnormal vira zero) vão ao interpretador. sc: escalar (só a lane 0).
 * O x86 compara subnormais exatos; o DE que isso deixa no MXCSR é limpo pelo próximo mx_clean. */
static int s_fcmpv(T *t, int q, int dbl, int kind, int abs, int n, int m, int d, int sc) {
    int ps = dbl ? XF_66 : 0;
    fl_clobber(t);
    x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 1u << 24);
    slow_if(t, CC_NE);
    s_ld(t, 0, n);
    if (kind >= 3 || m == 32) s_zero(t, 1); else s_ld(t, 1, m);   /* m = 32: zero */
    if (abs) {
        s_const(t, 2, dbl ? 0x7FFFFFFFFFFFFFFFull : 0x7FFFFFFF7FFFFFFFull);
        s_op(t, 0xDB, 0, 2); s_op(t, 0xDB, 1, 2);
    }
    x_movdqa_ld(B, 2, XR(0));
    xop2(B, ps, 0xC2, 2, XR(1)); xe8(B, 3);         /* cmpunord */
    xop2(B, XF_66, 0xD7, XAX, XR(2));               /* pmovmskb */
    x_test_ri(B, 0, XR(XAX), sc ? (dbl ? 0xFF : 0x0F) : q ? 0xFFFF : 0xFF);
    slow_if(t, CC_NE);
    int r = 0;
    if (kind == 0) { xop2(B, ps, 0xC2, 0, XR(1)); xe8(B, 0); }               /* n == m */
    else if (kind <= 2) { xop2(B, ps, 0xC2, 1, XR(0)); xe8(B, kind == 1 ? 2 : 1); r = 1; }   /* m <= n, m < n */
    else { xop2(B, ps, 0xC2, 0, XR(1)); xe8(B, kind == 3 ? 2 : 1); }         /* n <= 0, n < 0 */
    t->mxclean = 0;
    if (sc && !dbl) { s_const2(t, 2, 0xFFFFFFFFull, 0); s_op(t, 0xDB, r, 2); }
    s_st(t, d, r, q && !sc);
    return 1;
}
/* FCVT{N,P,M,Z,A}{S,U} de S/D para inteiro do mesmo tamanho (vetor ou escalar). mode: 0 N (par),
 * 1 P (teto), 2 M (chão), 3 Z, 4 A (empate longe do zero). O valor é arredondado no FP (roundps/
 * roundsd: o PE dá o IXC) e então truncado; A = trunc(x) ± 1 quando |x - trunc(x)| >= 0,5 (resto
 * exato). O que o x86 não converte igual ao ARM vai ao interpretador antes de gravar: resultado
 * "indefinido" do cvtt (NaN, fora da faixa, e o -2^31/-2^63 exato, raro), sem sinal com o bit de
 * sinal ligado ou >= 2^31/2^63, e FPCR.FZ (IDC). Lanes de D: resultados em xmm1/xmm2 e só então V[d]. */
static void s_fround(T *t, int dbl, int packed, int x, int mode) {   /* x = arredondado(x); usa xmm3..xmm5 */
    if (mode == 3 && !packed) return;               /* Z: o cvtt já trunca */
    int kind = (packed ? 2 : 0) + dbl;
    if (mode != 4) {
        static const int rc[4] = { 0, 2, 1, 3 };    /* N par, P teto, M chão, Z trunca */
        static const unsigned op[4] = { 0x0A, 0x0B, 0x08, 0x09 };
        xop3(B, XF_66, 0x3A, op[kind], x, XR(x)); xe8(B, (a64_u8)rc[mode]);
        return;
    }
    int ps = dbl ? XF_66 : 0, sd = packed ? ps : dbl ? XF_F2 : XF_F3;
    static const unsigned op[4] = { 0x0A, 0x0B, 0x08, 0x09 };
    x_movdqa_ld(B, 3, XR(x));
    xop3(B, XF_66, 0x3A, op[kind], x, XR(x)); xe8(B, 3);   /* x = trunc */
    xop2(B, sd, 0x5C, 3, XR(x));                   /* xmm3 = resto (exato) */
    /* delta = copysign(1, resto) onde |resto| >= 0,5; o resultado só troca nessas lanes (somar +0
     * nas outras mudaria -0 em +0: FRINTA(-0,3) = -0) */
    x_movdqa_ld(B, 4, XR(3));
    s_const(t, 5, dbl ? 0x7FFFFFFFFFFFFFFFull : 0x7FFFFFFF7FFFFFFFull);
    xop2(B, ps, 0x54, 4, XR(5));                    /* |resto| */
    s_const(t, 5, dbl ? 0x3FE0000000000000ull : 0x3F0000003F000000ull);
    xop2(B, ps, 0xC2, 5, XR(4)); xe8(B, 2);        /* xmm5 = 0,5 <= |resto| */
    s_const(t, 4, dbl ? 0x8000000000000000ull : 0x8000000080000000ull);
    xop2(B, ps, 0x54, 3, XR(4));                    /* sinal do resto */
    s_const(t, 4, dbl ? 0x3FF0000000000000ull : 0x3F8000003F800000ull);
    xop2(B, ps, 0x56, 4, XR(3));                    /* ±1 */
    xop2(B, ps, 0x54, 4, XR(5));
    xop2(B, ps, 0x58, 4, XR(x));                    /* x ± 1 */
    xop2(B, ps, 0x54, 4, XR(5));
    xop2(B, ps, 0x55, 5, XR(x));                    /* andnps: x onde não muda */
    xop2(B, ps, 0x56, 5, XR(4));
    x_movdqa_ld(B, x, XR(5));
}
static int s_fcvt_vec_f(T *t, int q, int dbl, int u, int mode, int n, int d, int sc, int fbits);
static int s_fcvt_vec(T *t, int q, int dbl, int u, int mode, int n, int d, int sc) { return s_fcvt_vec_f(t, q, dbl, u, mode, n, d, sc, 0); }
/* fbits: ponto fixo (FCVTZS/FCVTZU #fbits): x * 2^fbits antes, exato (estouro vira inf e cai no
 * resultado indefinido do cvtt) */
static int s_fcvt_vec_f(T *t, int q, int dbl, int u, int mode, int n, int d, int sc, int fbits) {
    if (mode != 3 && !jit_g.sse41) return 0;
    fl_clobber(t);
    x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 1u << 24);
    slow_if(t, CC_NE);
    mx_clean(t);
    if (!dbl) {
        int req = sc ? 0x0F : q ? 0xFFFF : 0xFF;
        if (sc) x_movd_ld(B, 0, VO(n)); else if (q) s_ld(t, 0, n); else x_movq_ld(B, 0, VO(n));
        if (fbits) { s_const(t, 2, (a64_u64)(127 + fbits) << 23 | (a64_u64)(127 + fbits) << 55); xop2(B, 0, 0x59, 0, XR(2)); }
        if (u) {
            s_zero(t, 2); s_op(t, 0x66, 2, 0);                  /* 0 > bits: sinal ligado */
            s_const(t, 4, 0x4EFFFFFF4EFFFFFFull);
            x_movdqa_ld(B, 3, XR(0)); s_op(t, 0x66, 3, 4);      /* >= 2^31 ou NaN */
            s_op(t, 0xEB, 2, 3);
            xop2(B, XF_66, 0xD7, XAX, XR(2));
            x_test_ri(B, 0, XR(XAX), req);
            slow_if(t, CC_NE);
        }
        if (mode != 3) s_fround(t, 0, 1, 0, mode);
        xop2(B, XF_F3, 0x5B, 0, XR(0));                         /* cvttps2dq */
        xop2(B, 0, 0xAE, 3, XM(XSP, 0));                        /* stmxcsr */
        t->mxclean = 0;
        if (!u) {
            s_const(t, 2, 0x8000000080000000ull);
            x_movdqa_ld(B, 3, XR(0)); s_op(t, 0x76, 3, 2);
            xop2(B, XF_66, 0xD7, XAX, XR(3));
            x_test_ri(B, 0, XR(XAX), req);
            slow_if(t, CC_NE);
        }
        ixc_if_pe(t);
        s_st(t, d, 0, q && !sc);
        return 1;
    }
    for (int e = 0; e < (sc ? 1 : 2); e++) {
        x_mov_rm(B, 1, XAX, VOE(n, 8 * e));
        if (u) { x_mov_ri(B, XCX, 0x43DFFFFFFFFFFFFFull); x_alu_rr(B, 1, A_CMP, XAX, XCX); slow_if(t, CC_A); }
        xop2(B, XF_66 | XF_W, 0x6E, 0, XR(XAX));               /* movq xmm0, rax */
        if (fbits) { x_mov_ri(B, XCX, (a64_u64)(1023 + fbits) << 52); xop2(B, XF_66 | XF_W, 0x6E, 2, XR(XCX)); xop2(B, XF_F2, 0x59, 0, XR(2)); }
        s_fround(t, 1, 0, 0, mode);
        xop2(B, XF_F2 | XF_W, 0x2C, XAX, XR(0));               /* cvttsd2si rax, xmm0 */
        t->mxclean = 0;
        if (!u) { x_alu_rr(B, 1, A_XOR, XCX, XCX); x_alu_rr(B, 1, A_SUB, XCX, XAX); slow_if(t, CC_O); }   /* rax = INT64_MIN */
        xop2(B, XF_66 | XF_W, 0x6E, 1 + e, XR(XAX));
    }
    xop2(B, 0, 0xAE, 3, XM(XSP, 0));
    ixc_if_pe(t);
    if (!sc) s_op(t, 0x6C, 1, 2);                               /* punpcklqdq */
    s_st(t, d, 1, !sc);
    return 1;
}
static int s_fcvtz_vec(T *t, int q, int dbl, int u, int n, int d, int sc) { return s_fcvt_vec(t, q, dbl, u, 3, n, d, sc); }
/* SDOT / UDOT / USDOT / SUDOT: cada lane de 32 bits soma 4 produtos de bytes. Bytes alargados a
 * 16 bits (pmovsx/zxbw), pmaddwd soma pares (|produto| <= 2^16, sem saturar) e phaddd junta os
 * pares em quádruplas. sa/sb: n/m com sinal. lane >= 0: m é o grupo de 32 bits difundido. */
static int s_dot(T *t, int q, int sa, int sb, int n, int m, int lane, int d) {
    if (!jit_g.sse41 || !jit_g.ssse3) return 0;
    s_ld(t, 0, n);
    if (lane < 0) s_ld(t, 1, m);
    else { xop2(B, XF_66, 0x70, 1, VO(m)); xe8(B, (a64_u8)(lane * 0x55)); }
    s_op38(t, sa ? 0x20 : 0x30, 2, 0);             /* pmovsxbw / pmovzxbw */
    s_op38(t, sb ? 0x20 : 0x30, 3, 1);
    s_op(t, 0xF5, 2, 3);                            /* pmaddwd */
    if (q) {
        s_shiftdq(t, 0, 0, 8); s_shiftdq(t, 1, 0, 8);
        s_op38(t, sa ? 0x20 : 0x30, 3, 0);
        s_op38(t, sb ? 0x20 : 0x30, 4, 1);
        s_op(t, 0xF5, 3, 4);
        s_op38(t, 0x02, 2, 3);                      /* phaddd */
    } else s_op38(t, 0x02, 2, 2);
    s_ld(t, 1, d);
    s_op(t, 0xFE, 2, 1);                            /* paddd */
    s_st(t, d, 2, q);
    return 1;
}
/* FMUL / FMLA / FMLS escalares de S/D por elemento: m = V[m].lane. Mesmo critério do fpv_core:
 * FPCR fora do padrão, exceção do MXCSR ou resultado subnormal/inf/NaN vão ao interpretador. */
static int s_fpsc_elem(T *t, int kind, int dbl, int n, int m, int lane, int d) {   /* kind 0 FMUL, 1 FMLA, 2 FMLS */
    if (kind && !jit_g.fma) return 0;
    fl_clobber(t);
    mx_clean(t);
    x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 0x01C00000);
    slow_if(t, CC_NE);
    xo em = VOE(m, lane << (dbl ? 3 : 2));
    if (dbl) x_movq_ld(B, 2, em); else x_movd_ld(B, 2, em);
    if (kind) {
        if (dbl) { x_movq_ld(B, 0, VO(d)); x_movq_ld(B, 1, VO(n)); } else { x_movd_ld(B, 0, VO(d)); x_movd_ld(B, 1, VO(n)); }
        vex_fma_r(t, kind == 1 ? 0xB9 : 0xBD, dbl, 0, 1, 2);   /* vfmadd231 / vfnmadd231 escalar */
    } else {
        if (dbl) x_movq_ld(B, 0, VO(n)); else x_movd_ld(B, 0, VO(n));
        xop2(B, dbl ? XF_F2 : XF_F3, 0x59, 0, XR(2));
    }
    xop2(B, 0, 0xAE, 3, XM(XSP, 0));
    x_test8_mi(B, XM(XSP, 0), 0x1F);
    slow_if(t, CC_NE);
    s_lanecheck(t, dbl, 0);
    ixc_if_pe(t);
    s_st(t, d, 0, 0);
    return 1;
}
/* FADDP escalar (Sd/Dd = n[0] + n[1]) e vetorial 2S: haddps/haddpd somam na mesma ordem */
static int s_faddp_lo(T *t, int dbl, int sc, int n, int m, int d) {
    fl_clobber(t);
    mx_clean(t);
    x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 0x01C00000);
    slow_if(t, CC_NE);
    if (dbl) s_ld(t, 0, n); else x_movq_ld(B, 0, VO(n));
    if (sc) xop2(B, dbl ? XF_66 : XF_F2, 0x7C, 0, XR(0));
    else {                                          /* 2S: [n0+n1, 0, m0+m1, 0] → lanes 0 e 2 */
        x_movq_ld(B, 1, VO(m));
        xop2(B, XF_F2, 0x7C, 0, XR(1));
        xop2(B, XF_66, 0x70, 0, XR(0)); xe8(B, 0x08);
    }
    if (sc) { if (dbl) xop2(B, XF_F3, 0x7E, 0, XR(0)); else { s_const2(t, 4, 0xFFFFFFFFull, 0); s_op(t, 0xDB, 0, 4); } }
    else xop2(B, XF_F3, 0x7E, 0, XR(0));            /* movq: zera 127:64 */
    xop2(B, 0, 0xAE, 3, XM(XSP, 0));
    x_test8_mi(B, XM(XSP, 0), 0x1F);
    slow_if(t, CC_NE);
    s_lanecheck(t, dbl, 0);
    ixc_if_pe(t);
    s_st(t, d, 0, 0);
    return 1;
}
/* FMAX FMIN FMAXNM FMINNM vetoriais de S/D: maxps/minps, com a ordem dos zeros do ARM
 * (a == b → a & b no max, a | b no min: max(-0, +0) = +0). NaN e FPCR.FZ: interpretador. */
static int s_fmaxmin_x(T *t, int q, int dbl, int mn, int n, int m, int d, int pair);
static int s_fmaxmin_vec(T *t, int q, int dbl, int mn, int n, int m, int d) { return s_fmaxmin_x(t, q, dbl, mn, n, m, d, -1); }
/* pair >= 0: FMAXP FMINP FMAXNMP FMINNMP (pares vizinhos de n e depois de m) */
static int s_fmaxmin_x(T *t, int q, int dbl, int mn, int n, int m, int d, int pair) {
    int ps = dbl ? XF_66 : 0;
    fl_clobber(t);
    x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 1u << 24);
    slow_if(t, CC_NE);
    if (pair < 0) { if (q) { s_ld(t, 0, n); s_ld(t, 1, m); } else { x_movq_ld(B, 0, VO(n)); x_movq_ld(B, 1, VO(m)); } }
    else if (dbl) {                                 /* pares de D: [n0, m0] × [n1, m1] */
        s_ld(t, 0, n); s_ld(t, 2, m);
        x_movdqa_ld(B, 1, XR(0));
        xop2(B, XF_66, 0x14, 0, XR(2));             /* unpcklpd */
        xop2(B, XF_66, 0x15, 1, XR(2));             /* unpckhpd */
    } else if (q) {                                 /* 4S: [n0 n2 m0 m2] × [n1 n3 m1 m3] */
        s_ld(t, 0, n); s_ld(t, 2, m);
        x_movdqa_ld(B, 1, XR(0));
        xop2(B, 0, 0xC6, 0, XR(2)); xe8(B, 0x88);   /* shufps */
        xop2(B, 0, 0xC6, 1, XR(2)); xe8(B, 0xDD);
    } else {                                        /* 2S: [n0 m0] × [n1 m1] */
        x_movq_ld(B, 0, VO(n)); x_movq_ld(B, 2, VO(m));
        s_op(t, 0x6C, 0, 2);                        /* [n0 n1 m0 m1] */
        x_movdqa_ld(B, 1, XR(0));
        xop2(B, 0, 0xC6, 0, XR(0)); xe8(B, 0x88);
        xop2(B, 0, 0xC6, 1, XR(1)); xe8(B, 0xDD);
        s_op(t, 0x6C, 0, 0); s_op(t, 0x6C, 1, 1);   /* só as 2 lanes de baixo valem: repete */
    }
    x_movdqa_ld(B, 2, XR(0));
    xop2(B, ps, 0xC2, 2, XR(1)); xe8(B, 3);         /* cmpunord */
    xop2(B, XF_66, 0xD7, XAX, XR(2));
    x_test_ri(B, 0, XR(XAX), q ? 0xFFFF : 0xFF);
    slow_if(t, CC_NE);
    x_movdqa_ld(B, 2, XR(0));
    xop2(B, ps, 0xC2, 2, XR(1)); xe8(B, 0);         /* xmm2 = a == b */
    x_movdqa_ld(B, 3, XR(0));
    xop2(B, ps, mn ? 0x56 : 0x54, 3, XR(1));        /* orps / andps */
    xop2(B, ps, mn ? 0x5D : 0x5F, 0, XR(1));        /* minps / maxps */
    s_op(t, 0xDB, 3, 2);
    xop2(B, XF_66, 0xDF, 2, XR(0));                 /* ~eq & max */
    s_op(t, 0xEB, 2, 3);
    t->mxclean = 0;
    s_st(t, d, 2, q);
    return 1;
}
/* Comparações FP16 vetoriais (4H/8H): kind como no s_fcmpv (0 EQ, 1 GE, 2 GT, 3 LE0, 4 LT0;
 * m = 32 compara com zero; abs = FACGE/FACGT). As metades viram f32 (exato), a comparação é a do
 * f32 e as máscaras de 32 bits voltam a 16 com packssdw. NaN e FPCR.FZ16 vão ao interpretador. */
static int s_fcmp16(T *t, int q, int kind, int abs, int n, int m, int d) {
    if (!jit_g.f16c) return 0;
    fl_clobber(t);
    x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 1u << 19);
    slow_if(t, CC_NE);
    for (int half = 0; half < (q ? 2 : 1); half++) {
        int r = half ? 5 : 0;
        x_movq_ld(B, 1, VOE(n, 8 * half)); vcvtph2ps_r(t, 1, 1);
        if (kind >= 3 || m == 32) s_zero(t, 2); else { x_movq_ld(B, 2, VOE(m, 8 * half)); vcvtph2ps_r(t, 2, 2); }
        if (abs) { s_const(t, 3, 0x7FFFFFFF7FFFFFFFull); xop2(B, 0, 0x54, 1, XR(3)); xop2(B, 0, 0x54, 2, XR(3)); }
        x_movdqa_ld(B, 3, XR(1));
        xop2(B, 0, 0xC2, 3, XR(2)); xe8(B, 3);      /* cmpunordps */
        xop2(B, XF_66, 0xD7, XAX, XR(3));
        x_test_rr(B, 0, XAX, XAX);
        slow_if(t, CC_NE);
        if (kind == 0) { xop2(B, 0, 0xC2, 1, XR(2)); xe8(B, 0); x_movdqa_ld(B, r, XR(1)); }
        else if (kind <= 2) { xop2(B, 0, 0xC2, 2, XR(1)); xe8(B, kind == 1 ? 2 : 1); x_movdqa_ld(B, r, XR(2)); }
        else { xop2(B, 0, 0xC2, 1, XR(2)); xe8(B, kind == 3 ? 2 : 1); x_movdqa_ld(B, r, XR(1)); }
    }
    s_op(t, 0x6B, 0, q ? 5 : 0);                    /* packssdw: máscaras de 16 bits */
    t->mxclean = 0;
    s_st(t, d, 0, q);
    return 1;
}
/* FMAX FMIN FMAXNM FMINNM de 4H/8H: metades em f32 (exato), max/min com a ordem dos zeros do ARM
 * (como no s_fmaxmin_vec) e volta a f16 (exato: o resultado é uma das entradas). NaN e FZ16:
 * interpretador. */
static int s_fmaxmin16(T *t, int q, int mn, int n, int m, int d) {
    if (!jit_g.f16c) return 0;
    fl_clobber(t);
    x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 1u << 19);
    slow_if(t, CC_NE);
    for (int half = 0; half < (q ? 2 : 1); half++) {
        int r = half ? 5 : 0;
        x_movq_ld(B, 1, VOE(n, 8 * half)); vcvtph2ps_r(t, 1, 1);
        x_movq_ld(B, 2, VOE(m, 8 * half)); vcvtph2ps_r(t, 2, 2);
        x_movdqa_ld(B, 3, XR(1));
        xop2(B, 0, 0xC2, 3, XR(2)); xe8(B, 3);      /* cmpunordps */
        xop2(B, XF_66, 0xD7, XAX, XR(3));
        x_test_rr(B, 0, XAX, XAX);
        slow_if(t, CC_NE);
        x_movdqa_ld(B, 3, XR(1));
        xop2(B, 0, 0xC2, 3, XR(2)); xe8(B, 0);      /* xmm3 = a == b */
        x_movdqa_ld(B, 4, XR(1));
        xop2(B, 0, mn ? 0x56 : 0x54, 4, XR(2));     /* orps / andps */
        xop2(B, 0, mn ? 0x5D : 0x5F, 1, XR(2));     /* minps / maxps */
        s_op(t, 0xDB, 4, 3);
        xop2(B, XF_66, 0xDF, 3, XR(1));             /* ~eq & max */
        s_op(t, 0xEB, 3, 4);
        vcvtps2ph_r(t, r, 3);
    }
    if (q) s_op(t, 0x6C, 0, 5);
    t->mxclean = 0;
    s_st(t, d, 0, q);
    return 1;
}
/* FRECPS (2 - n*m) e FRSQRTS ((3 - n*m) / 2) vetoriais de S/D com FMA (uma rodada só; a metade é
 * exata fora dos subnormais). 0 × inf (resultado especial do ARM), exceções do MXCSR e resultado
 * subnormal/inf/NaN vão ao interpretador. */
static int s_fstep(T *t, int q, int dbl, int rsq, int n, int m, int d) {
    if (!jit_g.fma) return 0;
    int ps = dbl ? XF_66 : 0;
    fl_clobber(t);
    mx_clean(t);
    x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 0x01C00000);
    slow_if(t, CC_NE);
    if (q) { s_ld(t, 1, n); s_ld(t, 2, m); } else { x_movq_ld(B, 1, VO(n)); x_movq_ld(B, 2, VO(m)); }
    s_const(t, 0, dbl ? (rsq ? 0x4008000000000000ull : 0x4000000000000000ull) : (rsq ? 0x4040000040400000ull : 0x4000000040000000ull));
    vex_fma_r(t, 0xBC, dbl, 0, 1, 2);               /* vfnmadd231: x0 = c - n*m */
    if (rsq) { s_const(t, 3, dbl ? 0x3FE0000000000000ull : 0x3F0000003F000000ull); xop2(B, ps, 0x59, 0, XR(3)); }
    xop2(B, 0, 0xAE, 3, XM(XSP, 0));
    x_test8_mi(B, XM(XSP, 0), 0x1F);
    slow_if(t, CC_NE);
    s_lanecheck(t, dbl, q);
    ixc_if_pe(t);
    s_st(t, d, 0, q);
    return 1;
}
static int s_fpvec(T *t, a64_u32 w) {
    int q = (int)BIT(w, 30), u = (int)BIT(w, 29), a = (int)BIT(w, 23), dbl = (int)BIT(w, 22), op = (int)BITS(w, 13, 11);
    int m = (int)BITS(w, 20, 16), n = (int)BITS(w, 9, 5), d = (int)(w & 31);
    if (dbl && !q) return 0;
    if (op == 4 && !(!u && a)) return s_fcmpv(t, q, dbl, !u ? 0 : a ? 2 : 1, 0, n, m, d, 0);   /* FCMEQ FCMGE FCMGT */
    if (op == 5 && u) return s_fcmpv(t, q, dbl, a ? 2 : 1, 1, n, m, d, 0);                  /* FACGE FACGT */
    if (!u && op == 2) return fpv_core(t, a ? 0x5C : 0x58, 0, dbl, q, d, n, m, -1);       /* FSUB / FADD */
    if (u && a && op == 2) return fpv_core_x(t, 0x5C, 0, dbl, q, d, n, m, -1, 1);         /* FABD */
    if (!u && !a && op == 3) return fpv_core(t, 0x59, 0, dbl, q, d, n, m, -1);            /* FMULX: 0 × inf dá IE → interpretador */
    if (!u && (op == 0 || op == 6)) return s_fmaxmin_vec(t, q, dbl, a, n, m, d);           /* FMAXNM FMINNM FMAX FMIN */
    if (u && (op == 0 || op == 6)) return s_fmaxmin_x(t, q, dbl, a, n, m, d, 1);          /* FMAXNMP FMINNMP FMAXP FMINP */
    if (!u && op == 7) return s_fstep(t, q, dbl, a, n, m, d);                              /* FRECPS FRSQRTS */
    if (u && !a && op == 3) return fpv_core(t, 0x59, 0, dbl, q, d, n, m, -1);             /* FMUL */
    if (u && !a && op == 7) return fpv_core(t, 0x5E, 0, dbl, q, d, n, m, -1);             /* FDIV */
    if (!u && op == 1 && jit_g.fma) return fpv_core(t, a ? 0xBC : 0xB8, 1, dbl, q, d, n, m, -1);   /* FMLS / FMLA */
    if (u && !a && op == 2) {                       /* FADDP: haddps/haddpd (SSE3) dão a mesma ordem */
        if (!q) return s_faddp_lo(t, 0, 0, n, m, d);
        fl_clobber(t);
        mx_clean(t);
        x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 0x01C00000);
        slow_if(t, CC_NE);
        s_ld(t, 0, n); s_ld(t, 1, m);
        xop2(B, dbl ? XF_66 : XF_F2, 0x7C, 0, XR(1));
        xop2(B, 0, 0xAE, 3, XM(XSP, 0));
        x_test8_mi(B, XM(XSP, 0), 0x1F);
        slow_if(t, CC_NE);
        s_lanecheck(t, dbl, 1);
        ixc_if_pe(t);
        s_st(t, d, 0, 1);
        return 1;
    }
    return 0;
}

/* AdvSIMD por elemento: MUL/MLA/MLS (H, S) e FMUL/FMLA/FMLS (S, D) */
static int s_indexed(T *t, a64_u32 w) {
    int q = (int)BIT(w, 30), u = (int)BIT(w, 29), size = (int)BITS(w, 23, 22), L = (int)BIT(w, 21), M = (int)BIT(w, 20);
    int rm = (int)BITS(w, 19, 16), op = (int)BITS(w, 15, 12), H = (int)BIT(w, 11), n = (int)BITS(w, 9, 5), d = (int)(w & 31);
    if (!u && (op == 9 || op == 1 || op == 5)) {    /* FMUL FMLA FMLS por elemento */
        if (size < 2) return 0;                     /* half: interpretador */
        int dbl = size == 3;
        if (dbl && (L || !q)) return 0;
        int lane = dbl ? H : (H << 1) | L, m = (M << 4) | rm;
        if (op == 9) return fpv_core(t, 0x59, 0, dbl, q, d, n, m, lane);
        if (!jit_g.fma) return 0;
        return fpv_core(t, op == 5 ? 0xBC : 0xB8, 1, dbl, q, d, n, m, lane);
    }
    int key = (u << 4) | op;
    if (!u && (op == 0x3 || op == 0x7 || op == 0xB || op == 0xC || op == 0xD) && (size == 1 || size == 2)) {
        int lane = size == 1 ? (H << 2) | (L << 1) | M : (H << 1) | L, m = size == 1 ? rm : (M << 4) | rm;
        if (op == 0xC || op == 0xD) {               /* SQDMULH SQRDMULH por elemento */
            if (size == 2) return s_qdmulh_s(t, q, op == 0xD, n, m, lane, d);
            return s_qdmulh_hl(t, q, op == 0xD, n, m, lane, d);
        }
        return s_sqdmull(t, q, size, op == 0x3 ? 1 : op == 0x7 ? 2 : 0, n, m, lane, d);   /* SQDMLAL SQDMLSL SQDMULL */
    }
    if ((op == 0xE && size == 2) || (op == 0xF && !u && (size == 2 || size == 0))) {   /* (S|U)DOT USDOT SUDOT por elemento */
        int lane = (H << 1) | L, m = (M << 4) | rm;
        if (op == 0xE) return s_dot(t, q, !u, !u, n, m, lane, d);
        return size == 2 ? s_dot(t, q, 0, 1, n, m, lane, d) : s_dot(t, q, 1, 0, n, m, lane, d);
    }
    if (op == 0x2 || op == 0x6 || op == 0xA) {      /* (S|U)MLAL (S|U)MLSL (S|U)MULL por elemento */
        int sgn = !u;
        if ((size != 1 && size != 2) || !jit_g.sse41) return 0;
        int idx = size == 1 ? (H << 2) | (L << 1) | M : (H << 1) | L, m = size == 1 ? rm : (M << 4) | rm;
        static const unsigned lo[3] = { 0x60, 0x61, 0x62 };
        fl_clobber(t);
        if (size == 1) x_movzx16(B, XAX, VOE(m, 2 * idx)); else x_mov_rm(B, 0, XAX, VOE(m, 4 * idx));
        s_replicate(t, size);
        xop2(B, XF_66 | XF_W, 0x6E, 1, XR(XAX));   /* xmm1 = elemento nas lanes estreitas de baixo */
        s_zero(t, 5);
        if (sgn) s_cmp(t, 0, size, 5, 1);
        s_op(t, lo[size], 1, 5);                    /* alargado */
        s_widen(t, 0, n, q, size, sgn);
        if (size == 1) s_op38(t, 0x40, 0, 1);       /* pmulld */
        else if (sgn) s_op38(t, 0x28, 0, 1);        /* pmuldq */
        else s_op(t, 0xF4, 0, 1);                   /* pmuludq */
        if (op != 0xA) {
            s_ld(t, 2, d);
            s_op(t, op == 0x2 ? (size == 1 ? 0xFE : 0xD4) : (size == 1 ? 0xFA : 0xFB), 2, 0);
            x_movdqa_ld(B, 0, XR(2));
        }
        s_st(t, d, 0, 1);
        return 1;
    }
    if (key != 0x08 && key != 0x10 && key != 0x14) return 0;   /* MUL MLA MLS */
    if (size != 1 && size != 2) return 0;
    if (size == 2 && !jit_g.sse41) return 0;
    int idx = size == 1 ? (H << 2) | (L << 1) | M : (H << 1) | L, m = size == 1 ? rm : (M << 4) | rm;
    fl_clobber(t);
    if (size == 1) x_movzx16(B, XAX, VOE(m, 2 * idx)); else x_mov_rm(B, 0, XAX, VOE(m, 4 * idx));
    s_replicate(t, size);
    xop2(B, XF_66 | XF_W, 0x6E, 1, XR(XAX));
    s_op(t, 0x6C, 1, 1);                            /* xmm1 = elemento em todas as lanes */
    s_ld(t, 0, n);
    if (size == 1) s_op(t, 0xD5, 0, 1); else s_op38(t, 0x40, 0, 1);   /* pmullw / pmulld */
    if (key != 0x08) {
        s_ld(t, 2, d);
        unsigned add = size == 1 ? 0xFD : 0xFE, sub = size == 1 ? 0xF9 : 0xFA;
        if (key == 0x10) { s_op(t, add, 2, 0); x_movdqa_ld(B, 0, XR(2)); }
        else { s_op(t, sub, 2, 0); x_movdqa_ld(B, 0, XR(2)); }
    }
    s_st(t, d, 0, q);
    return 1;
}

/* 3diff: (S|U)ADDL/ADDW/SUBL/SUBW, (S|U)MULL, (S|U)MLAL, (S|U)MLSL; "2" = metade de cima */
static void s_widen(T *t, int x, int v, int hi, int sz, int sgn) {   /* metade de V[v] alargada em x (usa xmm5) */
    static const unsigned lo[3] = { 0x60, 0x61, 0x62 };
    x_movq_ld(B, x, hi ? VOE(v, 8) : VO(v));
    s_zero(t, 5);
    if (sgn) s_cmp(t, 0, sz, 5, x);                 /* xmm5 = 0 > x */
    s_op(t, lo[sz], x, 5);
}
static int s_3diff(T *t, a64_u32 w) {
    int q = (int)BIT(w, 30), u = (int)BIT(w, 29), size = (int)BITS(w, 23, 22), op = (int)BITS(w, 15, 12);
    int m = (int)BITS(w, 20, 16), n = (int)BITS(w, 9, 5), d = (int)(w & 31);
    if (op == 14 && size == 3 && !u) return s_pmull64(t, q, n, m, d);   /* PMULL/PMULL2 de 64 bits */
    if (size == 3) return 0;
    static const unsigned add[3] = { 0xFD, 0xFE, 0xD4 }, sub[3] = { 0xF9, 0xFA, 0xFB };
    int sgn = !u;
    switch (op) {
    case 0: case 1: case 2: case 3:                 /* ADDL ADDW SUBL SUBW */
        if (op & 1) s_ld(t, 0, n); else s_widen(t, 0, n, q, size, sgn);
        s_widen(t, 1, m, q, size, sgn);
        s_op(t, (op & 2) ? sub[size] : add[size], 0, 1);
        s_st(t, d, 0, 1);
        return 1;
    case 4: case 6:                                 /* ADDHN RADDHN / SUBHN RSUBHN */
        return s_addhn(t, q, u, size, op == 6, n, m, d);
    case 9: case 11: case 13:                       /* SQDMLAL SQDMLSL SQDMULL */
        if (u) return 0;
        return s_sqdmull(t, q, size, op == 9 ? 1 : op == 11 ? 2 : 0, n, m, -1, d);
    case 5: case 7:                                 /* ABAL / ABDL: |a - b| nas lanes largas */
        if (size < 2 && !jit_g.ssse3) return 0;
        s_widen(t, 0, n, q, size, sgn);
        s_widen(t, 1, m, q, size, sgn);
        s_op(t, sub[size], 0, 1);
        if (size == 2) { x_movdqa_ld(B, 1, XR(0)); s_signmask(t, 1, 64); s_op(t, 0xEF, 0, 1); s_op(t, 0xFB, 0, 1); }
        else s_op38(t, size == 0 ? 0x1D : 0x1E, 0, 0);   /* pabsw / pabsd */
        if (op == 5) { s_ld(t, 1, d); s_op(t, add[size], 0, 1); }
        s_st(t, d, 0, 1);
        return 1;
    case 8: case 10: case 12:                       /* MLAL MLSL MULL */
        if (size == 1 && !jit_g.sse41) return 0;
        if (size == 2 && sgn && !jit_g.sse41) return 0;
        s_widen(t, 0, n, q, size, sgn);
        s_widen(t, 1, m, q, size, sgn);
        if (size == 0) s_op(t, 0xD5, 0, 1);         /* pmullw: 8x8 → 16 */
        else if (size == 1) s_op38(t, 0x40, 0, 1);  /* pmulld: 16x16 → 32 */
        else if (sgn) s_op38(t, 0x28, 0, 1);        /* pmuldq: 32x32 → 64 com sinal */
        else s_op(t, 0xF4, 0, 1);                   /* pmuludq */
        if (op != 12) {
            s_ld(t, 2, d);
            s_op(t, op == 8 ? add[size] : sub[size], 2, 0);
            x_movdqa_ld(B, 0, XR(2));
        }
        s_st(t, d, 0, 1);
        return 1;
    }
    return 0;
}

/* ADDP (vetorial) e ADDP escalar (Dd = soma das duas lanes de 64) */
static int s_addp(T *t, int q, int size, int n, int m, int d) {
    if (size == 3 && !q) return 0;
    if (size == 3) {
        s_ld(t, 0, n); s_ld(t, 1, m);
        x_movdqa_ld(B, 2, XR(0));
        s_op(t, 0x6C, 0, 1);                        /* [n0, m0] */
        s_op(t, 0x6D, 2, 1);                        /* [n1, m1] */
        s_op(t, 0xD4, 0, 2);
        s_st(t, d, 0, 1);
        return 1;
    }
    if (!jit_g.ssse3) return 0;
    if (q) { s_ld(t, 0, n); s_ld(t, 1, m); }
    else { x_movq_ld(B, 0, VO(n)); x_movq_ld(B, 1, VO(m)); s_op(t, 0x6C, 0, 1); s_zero(t, 1); }   /* n_lo:m_lo */
    if (size == 1) s_op38(t, 0x01, 0, 1);           /* phaddw */
    else if (size == 2) s_op38(t, 0x02, 0, 1);      /* phaddd */
    else {                                          /* bytes: pares (par + ímpar) & 0xFF, empacotados */
        s_const(t, 4, 0x00FF00FF00FF00FFull);
        x_movdqa_ld(B, 2, XR(0)); x_movdqa_ld(B, 3, XR(1));
        xop2(B, XF_66, 0x71, 2, XR(0)); xe8(B, 8);  /* psrlw 8: ímpares */
        xop2(B, XF_66, 0x71, 2, XR(1)); xe8(B, 8);
        s_op(t, 0xDB, 2, 4); s_op(t, 0xDB, 3, 4);   /* pares */
        s_op(t, 0xFD, 0, 2); s_op(t, 0xFD, 1, 3);   /* somas de 16 bits */
        s_op(t, 0xDB, 0, 4); s_op(t, 0xDB, 1, 4);
        s_op(t, 0x67, 0, 1);                        /* packuswb (valores <= 0xFF) */
    }
    s_st(t, d, 0, q);
    return 1;
}

/* LD1/ST1 de uma lane e LD1R (uma estrutura, selem = 1), com e sem pós-índice: um acesso só */
static int s_ldst_single(T *t, a64_u32 w) {
    int q = (int)BIT(w, 30), L = (int)BIT(w, 22), R = (int)BIT(w, 21), post = (int)BIT(w, 23);
    int rm = (int)BITS(w, 20, 16), opcode = (int)BITS(w, 15, 13), S = (int)BIT(w, 12), size = (int)BITS(w, 11, 10);
    int rn = (int)BITS(w, 9, 5), rt = (int)(w & 31);
    if (!post && rm) return 0;
    int selem = (((opcode & 1) << 1) | R) + 1;      /* LD1..LD4 de uma lane / LD1R..LD4R */
    int scale = opcode >> 1, idx = 0, rep = 0;
    switch (scale) {
    case 3: if (!L || S) return 0; scale = size; rep = 1; break;
    case 0: idx = (q << 3) | (S << 2) | size; break;
    case 1: if (size & 1) return 0; idx = (q << 2) | (S << 1) | (size >> 1); break;
    default:
        if (size & 2) return 0;
        if (!(size & 1)) idx = (q << 1) | S;
        else { if (S) return 0; idx = q; scale = 3; }
        break;
    }
    int eb = 1 << scale;
    int hb = rget(t, rn);
    if (selem > 1) {                                /* vários acessos: tudo numa página, senão interp */
        fl_clobber_force(t);
        x_mov_rr(B, 0, XAX, hb);
        x_alu_ri(B, 0, A_AND, XR(XAX), 0xFFF);
        x_alu_ri(B, 0, A_CMP, XR(XAX), 0x1000 - selem * eb);
        slow_if(t, CC_A);
    }
    if (!L) { xmon_pre(t, XM(hb, 0), selem * eb); hb = rget(t, rn); }
    for (int s = 0; s < selem; s++) {
        xo mem = XM(hb, s * eb);
        int v = (rt + s) & 31;
        if (L) {
            if (!s) fp_mark(t);
            if (scale == 0) x_movzx8(B, XDX, mem); else if (scale == 1) x_movzx16(B, XDX, mem); else x_mov_rm(B, scale == 3, XDX, mem);
            if (rep) {
                fl_clobber(t);
                x_mov_rr(B, 1, XAX, XDX);
                s_replicate(t, scale);
                s_vstore64(t, v, q);
            } else {
                xo vv = VOE(v, idx << scale);
                if (scale == 0) x_mov8_mr(B, vv, XDX); else if (scale == 1) x_mov16_mr(B, vv, XDX); else x_mov_mr(B, scale == 3, vv, XDX);
            }
        } else {
            xo vv = VOE(v, idx << scale);
            if (scale == 0) x_movzx8(B, XDX, vv); else if (scale == 1) x_movzx16(B, XDX, vv); else x_mov_rm(B, scale == 3, XDX, vv);
            if (!s) fp_mark(t);
            if (scale == 0) x_mov8_mr(B, mem, XDX); else if (scale == 1) x_mov16_mr(B, mem, XDX); else x_mov_mr(B, scale == 3, mem, XDX);
        }
    }
    if (!L) xmon_post(t);
    if (post) {
        if (rm == 31) wb_base(t, rn, selem * eb);
        else { int hm = rget(t, rm); int h = rget(t, rn); rdef(t, rn); x_lea(B, 1, h, XMI(h, hm, 0, 0)); }
    }
    return 1;
}

/* criptografia: AES (AES-NI), PMULL de 64 bits (PCLMULQDQ), EOR3/BCAX/RAX1/XAR (SSE2).
 * AESE = aesenclast(d ^ n, 0); AESD = aesdeclast(d ^ n, 0); AESIMC = aesimc;
 * AESMC = aesenc(aesdeclast(x, 0), 0): aesdeclast desfaz ShiftRows e SubBytes, aesenc os refaz
 * (comutam: permutação de bytes × mapa byte a byte) e aplica MixColumns; a chave zero não muda nada.
 * SHA1H, SHA256 (H, H2, SU0, SU1) e SHA512 (H, H2, SU0, SU1) são inteiros do x86.
 * SHA-NI parte a rodada de outro jeito e não entra. */
/* SHA256/SHA512 em inteiros do x86 (não usa SHA-NI: a rodada não é a do ARM).
 * Os GPRs voláteis saem do cache; rbx/rbp/r12–r15 (e o cpu em r15) ficam. */
static void sha_spill(T *t) {
    static const int volat[] = { XSI, XDI, X8, X9, X10, X11 };
    fl_clobber(t);
    for (int k = 0; k < NHREGS; k++) {
        int h = HREGS[k], g = t->h2g[h];
        if (g >= 0 && (t->dirty & (1u << h))) { x_mov_mr(B, 1, XM(RCPU, OFF_X(g)), h); t->dirty &= ~(1u << h); }
    }
    for (unsigned k = 0; k < sizeof volat / sizeof volat[0]; k++) {
        int h = volat[k], g = t->h2g[h];
        if (g >= 0) t->g2h[g] = -1;
        t->h2g[h] = -1;
    }
}
/* eax = ror(src,a) ^ ror(src,b) ^ (c_shr ? src>>c : ror(src,c)). src fica. */
static void sha_mix32(T *t, int src, int a, int b, int c, int c_shr) {
    x_mov_rr(B, 0, XAX, src);
    x_shift_ri(B, 0, S_ROR, XAX, a);
    x_mov_rr(B, 0, XDX, src);
    x_shift_ri(B, 0, S_ROR, XDX, b);
    x_alu_rr(B, 0, A_XOR, XAX, XDX);
    x_mov_rr(B, 0, XDX, src);
    x_shift_ri(B, 0, c_shr ? S_SHR : S_ROR, XDX, c);
    x_alu_rr(B, 0, A_XOR, XAX, XDX);
}
/* SHA256SU0: r[e] = σ0(T[e]) + Vd[e], T = {Vd1, Vd2, Vd3, Vn0} */
static int s_sha256su0(T *t, a64_u32 w) {
    if ((w & 0xFFFFFC00) != 0x5E282800) return 0;
    int n = (int)BITS(w, 9, 5), d = (int)(w & 31);
    sha_spill(t);
    x_alu_ri(B, 1, A_SUB, XR(XSP), 32);
    x_mov_rm(B, 0, X8, VOE(d, 4));
    x_mov_rm(B, 0, X9, VOE(d, 8));
    x_mov_rm(B, 0, X10, VOE(d, 12));
    x_mov_rm(B, 0, X11, VOE(n, 0));
    int Ts[4] = { X8, X9, X10, X11 };
    for (int e = 0; e < 4; e++) {
        sha_mix32(t, Ts[e], 7, 18, 3, 1);
        x_alu_rm(B, 0, A_ADD, XAX, VOE(d, e * 4));
        x_mov_mr(B, 0, XM(XSP, e * 4), XAX);
    }
    for (int e = 0; e < 4; e++) {
        x_mov_rm(B, 0, X8, XM(XSP, e * 4));
        x_mov_mr(B, 0, VOE(d, e * 4), X8);
    }
    x_alu_ri(B, 1, A_ADD, XR(XSP), 32);
    return 1;
}
/* SHA256H / H2: quatro rodadas. H devolve X (começou em Vd); H2 devolve Y (começou em Vd). */
static int s_sha256h(T *t, a64_u32 w) {
    a64_u32 top = w & 0xFFE0FC00;
    int part1 = top == 0x5E004000;
    if (!part1 && top != 0x5E005000 && (w & 0xFFE0FC00) != 0x5E006000) return 0;
    int su1 = (w & 0xFFE0FC00) == 0x5E006000;
    int n = (int)BITS(w, 9, 5), m = (int)BITS(w, 20, 16), d = (int)(w & 31);
    sha_spill(t);
    if (su1) {
        /* T0 = {Vn1, Vn2, Vn3, Vm0}; el de Vm2, Vm3, depois dos resultados */
        x_mov_rm(B, 0, X8, VOE(n, 4));
        x_mov_rm(B, 0, X9, VOE(n, 8));
        x_mov_rm(B, 0, X10, VOE(n, 12));
        x_mov_rm(B, 0, X11, VOE(m, 0));
        int T0[4] = { X8, X9, X10, X11 };
        x_alu_ri(B, 1, A_SUB, XR(XSP), 32);
        for (int e = 0; e < 4; e++) {
            if (e < 2) x_mov_rm(B, 0, XCX, VOE(m, (2 + e) * 4));
            else x_mov_rm(B, 0, XCX, XM(XSP, (e - 2) * 4));
            sha_mix32(t, XCX, 17, 19, 10, 1);
            x_alu_rm(B, 0, A_ADD, XAX, VOE(d, e * 4));
            x_alu_rr(B, 0, A_ADD, XAX, T0[e]);
            x_mov_mr(B, 0, XM(XSP, e * 4), XAX);
        }
        for (int e = 0; e < 4; e++) {
            x_mov_rm(B, 0, X8, XM(XSP, e * 4));
            x_mov_mr(B, 0, VOE(d, e * 4), X8);
        }
        x_alu_ri(B, 1, A_ADD, XR(XSP), 32);
        return 1;
    }
    int xbase = part1 ? d : n, ybase = part1 ? n : d;
    x_alu_ri(B, 1, A_SUB, XR(XSP), 48);
    for (int e = 0; e < 4; e++) {
        x_mov_rm(B, 0, XAX, VOE(xbase, e * 4));
        x_mov_mr(B, 0, XM(XSP, e * 4), XAX);
        x_mov_rm(B, 0, XAX, VOE(ybase, e * 4));
        x_mov_mr(B, 0, XM(XSP, 16 + e * 4), XAX);
    }
    for (int e = 0; e < 4; e++) {
        x_mov_rm(B, 0, X8, XM(XSP, 20));                  /* Y1 */
        x_mov_rm(B, 0, X9, XM(XSP, 24));                  /* Y2 */
        x_alu_rr(B, 0, A_XOR, X8, X9);
        x_mov_rm(B, 0, XCX, XM(XSP, 16));                 /* Y0 */
        x_alu_rr(B, 0, A_AND, X8, XCX);
        x_alu_rr(B, 0, A_XOR, X8, X9);                    /* chs */
        x_mov_rm(B, 0, X9, XM(XSP, 0));                   /* X0 */
        x_mov_rm(B, 0, X10, XM(XSP, 4));                  /* X1 */
        x_mov_rr(B, 0, X11, X9);
        x_alu_rr(B, 0, A_AND, X11, X10);                  /* X0&X1 */
        x_alu_rr(B, 0, A_OR, X9, X10);                    /* X0|X1, X0 perdido */
        x_mov_rm(B, 0, X10, XM(XSP, 8));                  /* X2 */
        x_alu_rr(B, 0, A_AND, X9, X10);
        x_alu_rr(B, 0, A_OR, X9, X11);                    /* maj */
        x_mov_rm(B, 0, XCX, XM(XSP, 16));
        sha_mix32(t, XCX, 6, 11, 25, 0);                  /* σ1(Y0) */
        x_alu_rm(B, 0, A_ADD, XAX, XM(XSP, 28));          /* +Y3 */
        x_alu_rr(B, 0, A_ADD, XAX, X8);                   /* +chs */
        x_alu_rm(B, 0, A_ADD, XAX, VOE(m, e * 4));        /* +W */
        x_mov_rr(B, 0, X8, XAX);                          /* t */
        x_alu_rm(B, 0, A_ADD, XAX, XM(XSP, 12));
        x_mov_mr(B, 0, XM(XSP, 12), XAX);                 /* X3 novo */
        x_mov_rm(B, 0, XCX, XM(XSP, 0));
        sha_mix32(t, XCX, 2, 13, 22, 0);                  /* σ0(X0) */
        x_alu_rr(B, 0, A_ADD, XAX, X8);
        x_alu_rr(B, 0, A_ADD, XAX, X9);                   /* Y3 novo */
        x_mov_mr(B, 0, XM(XSP, 28), XAX);
        /* <Y,X> = ROL de 32: Y0 = X3, X0 = Y3, o resto desce */
        x_mov_rm(B, 0, X8, XM(XSP, 12));                  /* xt */
        x_mov_rm(B, 0, X9, XM(XSP, 28));                  /* yt */
        x_mov_rm(B, 0, XAX, XM(XSP, 24));
        x_mov_mr(B, 0, XM(XSP, 28), XAX);                 /* Y3=Y2 */
        x_mov_rm(B, 0, XAX, XM(XSP, 20));
        x_mov_mr(B, 0, XM(XSP, 24), XAX);                 /* Y2=Y1 */
        x_mov_rm(B, 0, XAX, XM(XSP, 16));
        x_mov_mr(B, 0, XM(XSP, 20), XAX);                 /* Y1=Y0 */
        x_mov_mr(B, 0, XM(XSP, 16), X8);                  /* Y0=xt */
        x_mov_rm(B, 0, XAX, XM(XSP, 8));
        x_mov_mr(B, 0, XM(XSP, 12), XAX);                 /* X3=X2 */
        x_mov_rm(B, 0, XAX, XM(XSP, 4));
        x_mov_mr(B, 0, XM(XSP, 8), XAX);                  /* X2=X1 */
        x_mov_rm(B, 0, XAX, XM(XSP, 0));
        x_mov_mr(B, 0, XM(XSP, 4), XAX);                  /* X1=X0 */
        x_mov_mr(B, 0, XM(XSP, 0), X9);                   /* X0=yt */
    }
    int dst = part1 ? 0 : 16;
    for (int e = 0; e < 4; e++) {
        x_mov_rm(B, 0, XAX, XM(XSP, dst + e * 4));
        x_mov_mr(B, 0, VOE(d, e * 4), XAX);
    }
    x_alu_ri(B, 1, A_ADD, XR(XSP), 48);
    return 1;
}

static int s_sha1h(T *t, a64_u32 w) {
    if ((w & 0xFFFFFC00) != 0x5E280800) return 0;
    int n = (int)BITS(w, 9, 5), d = (int)(w & 31);
    fl_clobber(t);
    x_mov_rm(B, 0, XAX, VO(n));
    x_shift_ri(B, 0, S_ROL, XAX, 30);
    s_wsc_rax(t, d);
    return 1;
}
/* SHA1SU1: T = {Vd0^Vn1, Vd1^Vn2, Vd2^Vn3, Vd3}; r[e] = rol(T[e], 1), r[3] ^= rol(T[0], 2) */
static int s_sha1su1(T *t, a64_u32 w) {
    if ((w & 0xFFFFFC00) != 0x5E281800) return 0;
    int n = (int)BITS(w, 9, 5), d = (int)(w & 31);
    sha_spill(t);
    int r[4] = { X8, X9, X10, X11 };
    for (int e = 0; e < 4; e++) {
        x_mov_rm(B, 0, r[e], VOE(d, e * 4));
        if (e < 3) x_alu_rm(B, 0, A_XOR, r[e], VOE(n, (e + 1) * 4));
    }
    x_mov_rr(B, 0, XAX, X8);
    x_shift_ri(B, 0, S_ROL, XAX, 2);
    for (int e = 0; e < 4; e++) x_shift_ri(B, 0, S_ROL, r[e], 1);
    x_alu_rr(B, 0, A_XOR, X11, XAX);
    for (int e = 0; e < 4; e++) x_mov_mr(B, 0, VOE(d, e * 4), r[e]);
    return 1;
}
/* SHA1C / SHA1P / SHA1M (X = Qd, Y = Sn, W = Vm) e SHA1SU0. Nas quatro rodadas o ROL(Y:X, 32) é só
 * troca de nomes: os cinco valores ficam em r8..r11 e rsi e o papel de cada um gira na tradução. */
static int s_sha1_3(T *t, a64_u32 w) {
    a64_u32 top = w & 0xFFE0FC00;
    if (top != 0x5E000000 && top != 0x5E001000 && top != 0x5E002000 && top != 0x5E003000) return 0;
    int op = (int)BITS(w, 14, 12), n = (int)BITS(w, 9, 5), m = (int)BITS(w, 20, 16), d = (int)(w & 31);
    if (op == 3) {                                /* SHA1SU0: {Xd1 ^ Xd0 ^ W0, Yn0 ^ Xd1 ^ W1} */
        fl_clobber(t);
        x_mov_rm(B, 1, XAX, VOE(d, 8));
        x_mov_rr(B, 1, XDX, XAX);
        x_alu_rm(B, 1, A_XOR, XAX, VO(d));
        x_alu_rm(B, 1, A_XOR, XAX, VO(m));
        x_alu_rm(B, 1, A_XOR, XDX, VO(n));
        x_alu_rm(B, 1, A_XOR, XDX, VOE(m, 8));
        x_mov_mr(B, 1, VO(d), XAX);
        x_mov_mr(B, 1, VOE(d, 8), XDX);
        return 1;
    }
    sha_spill(t);
    int r[5] = { X8, X9, X10, X11, XSI };         /* X0 X1 X2 X3 Y */
    for (int e = 0; e < 4; e++) x_mov_rm(B, 0, r[e], VOE(d, e * 4));
    x_mov_rm(B, 0, XSI, VO(n));
    for (int e = 0; e < 4; e++) {
        int x0 = r[0], x1 = r[1], x2 = r[2], x3 = r[3], y = r[4];
        if (op == 0) {                            /* choose(x1, x2, x3) = ((x2 ^ x3) & x1) ^ x3 */
            x_mov_rr(B, 0, XDX, x2);
            x_alu_rr(B, 0, A_XOR, XDX, x3);
            x_alu_rr(B, 0, A_AND, XDX, x1);
            x_alu_rr(B, 0, A_XOR, XDX, x3);
        } else if (op == 1) {                     /* parity */
            x_mov_rr(B, 0, XDX, x1);
            x_alu_rr(B, 0, A_XOR, XDX, x2);
            x_alu_rr(B, 0, A_XOR, XDX, x3);
        } else {                                  /* majority(x1, x2, x3) = (x1 & x2) | ((x1 | x2) & x3) */
            x_mov_rr(B, 0, XDX, x1);
            x_alu_rr(B, 0, A_AND, XDX, x2);
            x_mov_rr(B, 0, XCX, x1);
            x_alu_rr(B, 0, A_OR, XCX, x2);
            x_alu_rr(B, 0, A_AND, XCX, x3);
            x_alu_rr(B, 0, A_OR, XDX, XCX);
        }
        x_alu_rr(B, 0, A_ADD, y, XDX);
        x_mov_rr(B, 0, XAX, x0);
        x_shift_ri(B, 0, S_ROL, XAX, 5);
        x_alu_rr(B, 0, A_ADD, y, XAX);
        x_alu_rm(B, 0, A_ADD, y, VOE(m, e * 4));
        x_shift_ri(B, 0, S_ROL, x1, 30);
        /* <Y, X> = ROL(Y : X, 32): X = {Y, X0, X1, X2}, Y = X3 */
        r[0] = y; r[1] = x0; r[2] = x1; r[3] = x2; r[4] = x3;
    }
    for (int e = 0; e < 4; e++) x_mov_mr(B, 0, VOE(d, e * 4), r[e]);
    return 1;
}
static int s_aes(T *t, a64_u32 w) {
    int op = (int)BITS(w, 16, 12), n = (int)BITS(w, 9, 5), d = (int)(w & 31);
    if (!jit_g.aes || op < 4 || op > 7) return 0;
    if (op == 7) { xop3(B, XF_66, 0x38, 0xDB, 0, VO(n)); s_st(t, d, 0, 1); return 1; }   /* AESIMC */
    s_ld(t, 0, n);
    s_zero(t, 1);
    if (op == 6) { s_op38(t, 0xDF, 0, 1); s_op38(t, 0xDC, 0, 1); }    /* AESMC */
    else {
        s_ld(t, 2, d);
        s_op(t, 0xEF, 0, 2);
        s_op38(t, op == 4 ? 0xDD : 0xDF, 0, 1);    /* aesenclast / aesdeclast */
    }
    s_st(t, d, 0, 1);
    return 1;
}
static int s_pmull64(T *t, int q, int n, int m, int d) {
    if (!jit_g.pclmul) return 0;
    s_ld(t, 0, n);
    xop3(B, XF_66, 0x3A, 0x44, 0, VO(m));
    xe8(B, q ? 0x11 : 0x00);                        /* pclmulqdq: metade de baixo / de cima */
    s_st(t, d, 0, 1);
    return 1;
}
static void s_rol64(T *t, int x, int r) {          /* x = rol(x, r) em cada lane de 64 (usa xmm4) */
    r &= 63;
    if (!r) return;
    x_movdqa_ld(B, 4, XR(x));
    xop2(B, XF_66, 0x73, 6, XR(x)); xe8(B, (a64_u8)r);          /* psllq */
    xop2(B, XF_66, 0x73, 2, XR(4)); xe8(B, (a64_u8)(64 - r));   /* psrlq */
    s_op(t, 0xEB, x, 4);
}
/* SHA512H/H2/SU1/SU0. X=Vn, Y=Vm, W=Vd, como o interpretador. */
static void sha_mix64(T *t, int src, int a, int b, int c, int c_shr) {
    x_mov_rr(B, 1, XAX, src);
    x_shift_ri(B, 1, S_ROR, XAX, a);
    x_mov_rr(B, 1, XDX, src);
    x_shift_ri(B, 1, S_ROR, XDX, b);
    x_alu_rr(B, 1, A_XOR, XAX, XDX);
    x_mov_rr(B, 1, XDX, src);
    x_shift_ri(B, 1, c_shr ? S_SHR : S_ROR, XDX, c);
    x_alu_rr(B, 1, A_XOR, XAX, XDX);
}
static int s_sha512(T *t, a64_u32 w) {
    if ((w & 0xFF000000) != 0xCE000000) return 0;
    a64_u32 op = BITS(w, 23, 21);
    int n = (int)BITS(w, 9, 5), m = (int)BITS(w, 20, 16), d = (int)(w & 31);
    int kind = -1;
    if (op == 3 && BIT(w, 15) && !BIT(w, 14) && BITS(w, 13, 12) == 0) {
        unsigned sub = BITS(w, 11, 10);
        if (sub <= 2) kind = (int)sub;            /* 0 H, 1 H2, 2 SU1 */
    } else if (op == 6 && BITS(w, 20, 10) == 0x020) kind = 3; /* SU0 */
    if (kind < 0) return 0;
    sha_spill(t);
    if (kind == 2) {                              /* SU1 */
        x_mov_rm(B, 1, X8, VOE(n, 8));            /* X1 */
        x_mov_rm(B, 1, X9, VOE(n, 0));            /* X0 */
        sha_mix64(t, X8, 19, 61, 6, 1);
        x_alu_rm(B, 1, A_ADD, XAX, VOE(d, 8));
        x_alu_rm(B, 1, A_ADD, XAX, VOE(m, 8));
        x_mov_rr(B, 1, X10, XAX);                 /* r1 */
        sha_mix64(t, X9, 19, 61, 6, 1);
        x_alu_rm(B, 1, A_ADD, XAX, VOE(d, 0));
        x_alu_rm(B, 1, A_ADD, XAX, VOE(m, 0));
        x_mov_mr(B, 1, VOE(d, 0), XAX);
        x_mov_mr(B, 1, VOE(d, 8), X10);
        return 1;
    }
    if (kind == 3) {                              /* SU0 */
        x_mov_rm(B, 1, X8, VOE(d, 8));            /* W1 */
        x_mov_rm(B, 1, X9, VOE(n, 0));            /* X0 */
        sha_mix64(t, X8, 1, 8, 7, 1);
        x_alu_rm(B, 1, A_ADD, XAX, VOE(d, 0));
        x_mov_rr(B, 1, X10, XAX);                 /* r0 */
        sha_mix64(t, X9, 1, 8, 7, 1);
        x_alu_rm(B, 1, A_ADD, XAX, VOE(d, 8));
        x_mov_mr(B, 1, VOE(d, 8), XAX);
        x_mov_mr(B, 1, VOE(d, 0), X10);
        return 1;
    }
    /* H: hi primeiro. H2: hi com Σ0. */
    x_mov_rm(B, 1, X8, VOE(m, 0));                /* Y0 */
    x_mov_rm(B, 1, X9, VOE(m, 8));                /* Y1 */
    x_mov_rm(B, 1, X10, VOE(n, 0));               /* X0 */
    x_mov_rm(B, 1, X11, VOE(n, 8));               /* X1 */
    if (kind == 0) {
        sha_mix64(t, X9, 14, 18, 41, 0);
        x_mov_rr(B, 1, XDX, X9);
        x_alu_rr(B, 1, A_AND, XDX, X10);          /* Y1 & X0 */
        x_mov_ri(B, XCX, ~(a64_u64)0);
        x_alu_rr(B, 1, A_XOR, XCX, X9);           /* ~Y1 */
        x_alu_rr(B, 1, A_AND, XCX, X11);          /* ~Y1 & X1 */
        x_alu_rr(B, 1, A_XOR, XDX, XCX);
        x_alu_rr(B, 1, A_ADD, XAX, XDX);
        x_alu_rm(B, 1, A_ADD, XAX, VOE(d, 8));
        x_mov_rr(B, 1, XCX, XAX);                 /* hi */
        x_alu_rr(B, 1, A_ADD, XAX, X8);           /* tmp = hi+Y0 */
        x_push(B, XAX);
        x_mov_rm(B, 1, XAX, XM(XSP, 0));
        x_shift_ri(B, 1, S_ROR, XAX, 14);
        x_mov_rm(B, 1, XDX, XM(XSP, 0));
        x_shift_ri(B, 1, S_ROR, XDX, 18);
        x_alu_rr(B, 1, A_XOR, XAX, XDX);
        x_mov_rm(B, 1, XDX, XM(XSP, 0));
        x_shift_ri(B, 1, S_ROR, XDX, 41);
        x_alu_rr(B, 1, A_XOR, XAX, XDX);
        x_pop(B, XSI);                            /* tmp */
        x_mov_rr(B, 1, XDX, XSI);
        x_alu_rr(B, 1, A_AND, XDX, X9);           /* tmp & Y1 */
        x_mov_ri(B, XDI, ~(a64_u64)0);
        x_alu_rr(B, 1, A_XOR, XDI, XSI);
        x_alu_rr(B, 1, A_AND, XDI, X10);          /* ~tmp & X0 */
        x_alu_rr(B, 1, A_XOR, XDX, XDI);
        x_alu_rr(B, 1, A_ADD, XAX, XDX);
        x_alu_rm(B, 1, A_ADD, XAX, VOE(d, 0));
        x_mov_mr(B, 1, VOE(d, 0), XAX);
        x_mov_mr(B, 1, VOE(d, 8), XCX);
    } else {
        sha_mix64(t, X8, 28, 34, 39, 0);
        x_mov_rr(B, 1, XDX, X10);
        x_alu_rr(B, 1, A_AND, XDX, X9);           /* X0 & Y1 */
        x_mov_rr(B, 1, XCX, X10);
        x_alu_rr(B, 1, A_AND, XCX, X8);           /* X0 & Y0 */
        x_alu_rr(B, 1, A_XOR, XDX, XCX);
        x_mov_rr(B, 1, XCX, X9);
        x_alu_rr(B, 1, A_AND, XCX, X8);           /* Y1 & Y0 */
        x_alu_rr(B, 1, A_XOR, XDX, XCX);
        x_alu_rr(B, 1, A_ADD, XAX, XDX);
        x_alu_rm(B, 1, A_ADD, XAX, VOE(d, 8));
        x_mov_rr(B, 1, XCX, XAX);                 /* hi */
        sha_mix64(t, XCX, 28, 34, 39, 0);
        x_mov_rr(B, 1, XDX, XCX);
        x_alu_rr(B, 1, A_AND, XDX, X8);           /* hi & Y0 */
        x_mov_rr(B, 1, XSI, XCX);
        x_alu_rr(B, 1, A_AND, XSI, X9);           /* hi & Y1 */
        x_alu_rr(B, 1, A_XOR, XDX, XSI);
        x_mov_rr(B, 1, XSI, X9);
        x_alu_rr(B, 1, A_AND, XSI, X8);           /* Y1 & Y0 */
        x_alu_rr(B, 1, A_XOR, XDX, XSI);
        x_alu_rr(B, 1, A_ADD, XAX, XDX);
        x_alu_rm(B, 1, A_ADD, XAX, VOE(d, 0));
        x_mov_mr(B, 1, VOE(d, 0), XAX);
        x_mov_mr(B, 1, VOE(d, 8), XCX);
    }
    return 1;
}

static int s_crypto_c(T *t, a64_u32 w) {           /* op0 = 1100 */
    if (s_sha512(t, w)) return 1;
    if (BITS(w, 31, 24) != 0xCE) return 0;
    int m = (int)BITS(w, 20, 16), n = (int)BITS(w, 9, 5), d = (int)(w & 31), ra = (int)BITS(w, 14, 10);
    switch (BITS(w, 23, 21)) {
    case 0: case 1:                                 /* EOR3 / BCAX */
        if (BIT(w, 15)) return 0;
        s_ld(t, 0, n); s_ld(t, 1, m); s_ld(t, 2, ra);
        if (BIT(w, 21)) { s_op(t, 0xDF, 2, 1); s_op(t, 0xEF, 0, 2); }   /* n ^ (m & ~a) */
        else { s_op(t, 0xEF, 0, 1); s_op(t, 0xEF, 0, 2); }
        s_st(t, d, 0, 1);
        return 1;
    case 3:                                         /* RAX1; SHA512H/H2/SU1 saem em s_sha512 */
        if (!BIT(w, 15) || BIT(w, 14) || BITS(w, 13, 12) || BITS(w, 11, 10) != 3) return 0;
        s_ld(t, 1, m);
        s_rol64(t, 1, 1);
        s_ld(t, 0, n);
        s_op(t, 0xEF, 0, 1);
        s_st(t, d, 0, 1);
        return 1;
    case 4:                                         /* XAR: ror(n ^ m, imm6) */
        s_ld(t, 0, n); s_ld(t, 1, m);
        s_op(t, 0xEF, 0, 1);
        s_rol64(t, 0, 64 - (int)BITS(w, 15, 10));
        s_st(t, d, 0, 1);
        return 1;
    }
    return 0;
}

/* MXCSR de volta a 0x1F80. O PE que o x86 acumula não pode vazar para a instrução seguinte
 * quando o ARM não levanta IXC (FRINTN/M/P/Z/A/I, e o +0,5 do FCVTAS). */
static void mx_reset(T *t) {
    x_mov_mi(B, 0, XM(XSP, 4), 0x1F80);
    xop2(B, 0, 0xAE, 2, XM(XSP, 4));
    t->mxclean = 1;
}

/* cvtsi2ss/sd de rax. uns: o bit 63 pode estar ligado; converte h = (n >> 1) | (n & 1) e dobra.
 * O bit 0 vira "sticky": h tem os mesmos bits descartados que n (acima de 2^63 o ulp é pelo menos
 * 2^11 em f64), então o arredondamento e o PE são os de n; o dobro é exato. Sem o sticky,
 * h pode cair num empate que n não tem (2^63 + 1025 → 2^63 em vez de 2^63 + 2048). Usa rcx. */
static void s_cvtsi_rax(T *t, int dbl, int uns) {
    int pf = (dbl ? XF_F2 : XF_F3) | XF_W;
    if (!uns) { xop2(B, pf, 0x2A, 0, XR(XAX)); return; }
    x_test_rr(B, 1, XAX, XAX);
    a64_u8 *jp = x_jcc32(B, CC_NS);
    x_mov_rr(B, 1, XCX, XAX);
    x_alu_ri(B, 1, A_AND, XR(XCX), 1);
    x_shift_ri(B, 1, S_SHR, XAX, 1);
    x_alu_rr(B, 1, A_OR, XAX, XCX);
    xop2(B, pf, 0x2A, 0, XR(XAX));
    xop2(B, dbl ? XF_F2 : XF_F3, 0x58, 0, XR(0));
    a64_u8 *jd = x_jmp32(B);
    if (!t->b.ovf) x_patch32(jp, t->b.p);
    xop2(B, pf, 0x2A, 0, XR(XAX));
    if (!t->b.ovf) x_patch32(jd, t->b.p);
}

/* RC do MXCSR: 0 par, 1 chão, 2 teto, 3 trunca. Alguns hosts ignoram o imediato do
 * round* e usam só o MXCSR; outros honram o imediato e ignoram o MXCSR. Os dois
 * ficam com o mesmo modo, então o resultado coincide. mxclean deixa de valer. */
static void mx_set_rc(T *t, int mode) {
    x_mov_mi(B, 0, XM(XSP, 4), (int32_t)(0x1F80u | ((a64_u32)(mode & 3) << 13)));
    xop2(B, 0, 0xAE, 2, XM(XSP, 4));
    t->mxclean = 0;
}

/* kind: 0 roundss, 1 roundsd, 2 roundps, 3 roundpd. mode: 0 par, 1 chão, 2 teto, 3 trunca. */
static void s_round_packed(T *t, int kind, int dst, int src, int mode) {
    static const unsigned op[4] = { 0x0A, 0x0B, 0x08, 0x09 };
    mx_set_rc(t, mode);
    xop3(B, XF_66, 0x3A, op[kind], dst, XR(src));
    xe8(B, (a64_u8)(4 | (mode & 3)));
}

static void s_round_fpcr(T *t, int kind) {
    x_mov_rm(B, 0, XAX, XM(RCPU, OFF_FPCR));
    x_shift_ri(B, 0, S_SHR, XAX, 22);
    x_alu_ri(B, 0, A_AND, XR(XAX), 3);
    x_alu_ri(B, 0, A_CMP, XR(XAX), 1);
    a64_u8 *jp = x_jcc32(B, CC_E);
    x_alu_ri(B, 0, A_CMP, XR(XAX), 2);
    a64_u8 *jm = x_jcc32(B, CC_E);
    x_alu_ri(B, 0, A_CMP, XR(XAX), 3);
    a64_u8 *jz = x_jcc32(B, CC_E);
    s_round_packed(t, kind, 0, 0, 0);
    a64_u8 *d0 = x_jmp32(B);
    if (!t->b.ovf) x_patch32(jp, t->b.p);
    s_round_packed(t, kind, 0, 0, 2);
    a64_u8 *d1 = x_jmp32(B);
    if (!t->b.ovf) x_patch32(jm, t->b.p);
    s_round_packed(t, kind, 0, 0, 1);
    a64_u8 *d2 = x_jmp32(B);
    if (!t->b.ovf) x_patch32(jz, t->b.p);
    s_round_packed(t, kind, 0, 0, 3);
    if (!t->b.ovf) { x_patch32(d0, t->b.p); x_patch32(d1, t->b.p); x_patch32(d2, t->b.p); }
}

/* lane idx do xmm `src` em rax, zero-estendido. Usa xmm0 se idx != 0. */
static void s_xmm_lane(T *t, int src, int idx, int size) {
    int bytes = idx << size;
    if (bytes) { x_movdqa_ld(B, 0, XR(src)); s_shiftdq(t, 0, 0, bytes); src = 0; }
    if (size == 3) xop2(B, XF_66 | XF_W, 0x7E, src, XR(XAX));
    else if (size == 2) x_movd_st(B, XR(XAX), src);
    else if (size == 1) { x_movd_st(B, XR(XAX), src); x_movzx16(B, XAX, XR(XAX)); }
    else { x_movd_st(B, XR(XAX), src); x_movzx8(B, XAX, XR(XAX)); }
}

/* rax = valor (já estendido), rcx = contagem com sinal de 8 bits. Resultado mascarado em rax. */
static void s_apply_shl(T *t, int eb, int uns) {
    x_test_rr(B, 1, XCX, XCX);
    a64_u8 *jneg = x_jcc32(B, CC_S);
    x_alu_ri(B, 1, A_CMP, XR(XCX), eb);
    a64_u8 *jhi = x_jcc32(B, CC_AE);
    x_shift_cl(B, 1, S_SHL, XAX);
    a64_u8 *j1 = x_jmp32(B);
    if (!t->b.ovf) x_patch32(jhi, t->b.p);
    x_alu_rr(B, 1, A_XOR, XAX, XAX);
    a64_u8 *j2 = x_jmp32(B);
    if (!t->b.ovf) x_patch32(jneg, t->b.p);
    x_f7(B, 1, 3, XR(XCX));
    x_alu_ri(B, 1, A_CMP, XR(XCX), eb);
    a64_u8 *jge = x_jcc32(B, CC_AE);
    x_shift_cl(B, 1, uns ? S_SHR : S_SAR, XAX);
    a64_u8 *j3 = x_jmp32(B);
    if (!t->b.ovf) x_patch32(jge, t->b.p);
    if (uns) x_alu_rr(B, 1, A_XOR, XAX, XAX);
    else x_shift_ri(B, 1, S_SAR, XAX, 63);
    if (!t->b.ovf) { x_patch32(j1, t->b.p); x_patch32(j2, t->b.p); x_patch32(j3, t->b.p); }
    if (eb == 32) x_mov_rr(B, 0, XAX, XAX);
    else if (eb < 32) x_alu_ri(B, 1, A_AND, XR(XAX), eb == 8 ? 0xFF : 0xFFFF);
}

static void s_store_lane(T *t, int d, int size, int idx) {
    int off = idx << size;
    if (size >= 2) x_mov_mr(B, size == 3, VOE(d, off), XAX);
    else if (size == 1) x_mov16_mr(B, VOE(d, off), XAX);
    else x_mov8_mr(B, VOE(d, off), XAX);
}

/* SSHL/USHL. A contagem é o byte baixo da lane, com sinal. À direita, USHL é lógico e SSHL aritmético.
 * Contagem >= largura zera (ou preenche com o sinal, no deslocamento aritmético). */
static int s_shlreg(T *t, int q, int u, int size, int n, int m, int d, int scalar) {
    if (scalar) { if (size != 3) return 0; }
    else if (size == 3 && !q) return 0;
    int eb = 8 << size, ne = scalar ? 1 : (q ? 128 : 64) / eb;
    fl_clobber(t);
    if (scalar) { x_movq_ld(B, 2, VO(n)); x_movq_ld(B, 3, VO(m)); }
    else { s_ld(t, 2, n); s_ld(t, 3, m); }
    for (int e = 0; e < ne; e++) {
        s_xmm_lane(t, 2, e, size);
        if (!u && eb < 64) {
            if (eb == 32) x_movsxd(B, XAX, XR(XAX));
            else if (eb == 16) x_movsx16(B, 1, XAX, XR(XAX));
            else x_movsx8(B, 1, XAX, XR(XAX));
        }
        x_mov_rr(B, 1, XDX, XAX);
        s_xmm_lane(t, 3, e, size);
        x_movsx8(B, 1, XCX, XR(XAX));
        x_mov_rr(B, 1, XAX, XDX);
        s_apply_shl(t, eb, u);
        s_store_lane(t, d, size, e);
    }
    if (scalar || !q) x_mov_mi(B, 1, VOE(d, 8), 0);
    return 1;
}

static void s_pminmax(T *t, int dst, int src, int u, int mn, int size) {
    int sse2 = (size == 1 && !u) || (size == 0 && u);
    unsigned opc = 0;
    if (!u && size == 0) opc = mn ? 0x38 : 0x3C;
    else if (!u && size == 1) opc = mn ? 0xEA : 0xEE;
    else if (!u && size == 2) opc = mn ? 0x39 : 0x3D;
    else if (u && size == 0) opc = mn ? 0xDA : 0xDE;
    else if (u && size == 1) opc = mn ? 0x3A : 0x3E;
    else opc = mn ? 0x3B : 0x3F;
    if (sse2) s_op(t, opc, dst, src); else s_op38(t, opc, dst, src);
}

/* reduz pares adjacentes de xmm x para a metade baixa. Usa xmm1, xmm2 e xmm5. */
static void s_pair_reduce(T *t, int x, int u, int mn, int size) {
    if (size == 2) {
        xop2(B, XF_66, 0x70, 1, XR(x)); xe8(B, 0xB1);
        s_pminmax(t, x, 1, u, mn, size);
        xop2(B, XF_66, 0x70, x, XR(x)); xe8(B, 0x08);
        return;
    }
    x_movdqa_ld(B, 1, XR(x));
    if (size == 0) s_const2(t, 2, 0x0607040502030001ull, 0x0E0F0C0D0A0B0809ull);
    else s_const2(t, 2, 0x0504070601000302ull, 0x0D0C0F0E09080B0Aull);
    s_pshufb(t, 1, 2);
    s_pminmax(t, x, 1, u, mn, size);
    if (size == 0) s_const2(t, 2, 0x0E0C0A0806040200ull, 0x8080808080808080ull);
    else s_const2(t, 2, 0x0D0C090805040100ull, 0x8080808080808080ull);
    s_pshufb(t, x, 2);
}

/* SMAXP/UMAXP/SMINP/UMINP sobre concat(Vm:Vn). Q=0 usa só os 64 bits baixos de cada fonte. */
static int s_pairwise_mm(T *t, int q, int u, int size, int mn, int n, int m, int d) {
    int sse2 = (size == 1 && !u) || (size == 0 && u);
    if (size < 2 && !jit_g.ssse3) return 0;
    if (!sse2 && !jit_g.sse41) return 0;
    if (q) {
        s_ld(t, 0, n);
        s_pair_reduce(t, 0, u, mn, size);
        x_movdqa_ld(B, 4, XR(0));
        s_ld(t, 0, m);
        s_pair_reduce(t, 0, u, mn, size);
        s_op(t, 0x6C, 4, 0);
        s_st(t, d, 4, 1);
    } else {
        x_movq_ld(B, 0, VO(n));
        x_movq_ld(B, 1, VO(m));
        s_op(t, 0x6C, 0, 1);
        s_pair_reduce(t, 0, u, mn, size);
        s_st(t, d, 0, 0);
    }
    return 1;
}

static int s_rev(T *t, int q, int u, int op, int size, int n, int d) {
    if (!jit_g.ssse3) return 0;
    int eb = 8 << size, cb = op == 1 ? 16 : u ? 32 : 64;
    if (size > 2 || eb >= cb) return 0;
    a64_u64 lo, hi;
    if (cb == 16) { lo = 0x0607040502030001ull; hi = 0x0E0F0C0D0A0B0809ull; }
    else if (cb == 32 && eb == 8) { lo = 0x0405060700010203ull; hi = 0x0C0D0E0F08090A0Bull; }
    else if (cb == 32) { lo = 0x0504070601000302ull; hi = 0x0D0C0F0E09080B0Aull; }
    else if (eb == 8) { lo = 0x0001020304050607ull; hi = 0x08090A0B0C0D0E0Full; }
    else if (eb == 16) { lo = 0x0100030205040706ull; hi = 0x09080B0A0D0C0F0Eull; }
    else { lo = 0x0302010007060504ull; hi = 0x0B0A09080F0E0D0Cull; }
    s_ld(t, 0, n);
    s_const2(t, 1, lo, hi);
    s_pshufb(t, 0, 1);
    s_st(t, d, 0, q);
    return 1;
}

static int s_cnt(T *t, int q, int n, int d) {
    if (!jit_g.ssse3) return 0;
    s_ld(t, 0, n);
    s_const(t, 4, 0x0F0F0F0F0F0F0F0Full);
    x_movdqa_ld(B, 1, XR(0));
    s_op(t, 0xDB, 1, 4);
    xop2(B, XF_66, 0x71, 2, XR(0)); xe8(B, 4);
    s_op(t, 0xDB, 0, 4);
    s_const2(t, 2, 0x0302020102010100ull, 0x0403030203020201ull);
    x_movdqa_ld(B, 3, XR(2));
    s_pshufb(t, 2, 1);
    s_pshufb(t, 3, 0);
    s_op(t, 0xFC, 2, 3);
    s_st(t, d, 2, q);
    return 1;
}

/* ABS inteiro com wrap: 0x80 e INT64_MIN permanecem. pabsb/w/d no SSSE3; 64 bits na máscara de sinal. */
/* máscara do elemento escalar de 'size' em xmm4 (via s_const2: usa xmm5 e rax) e aplica em x */
static void s_scmask(T *t, int x, int size) {
    if (size == 3) return;
    s_const2(t, 4, (1ull << (8 << size)) - 1, 0);
    s_op(t, 0xDB, x, 4);
}
/* SQADD UQADD SQSUB UQSUB escalares de B/H/S/D: as outras lanes zeradas não saturam */
static int s_qaddsub_sc(T *t, int u, int size, int sub, int n, int m, int d) {
    if (size == 3 && u && !jit_g.sse42) return 0;
    x_movq_ld(B, 0, VO(n)); x_movq_ld(B, 1, VO(m));
    s_scmask(t, 0, size); s_scmask(t, 1, size);
    if (size >= 2) s_qaddsub_core(t, u, size, sub);
    else {
        static const unsigned sat[2][2][2] = { { { 0xEC, 0xDC }, { 0xE8, 0xD8 } }, { { 0xED, 0xDD }, { 0xE9, 0xD9 } } };
        static const unsigned wrap[2][2] = { { 0xFC, 0xF8 }, { 0xFD, 0xF9 } };
        x_movdqa_ld(B, 3, XR(1));
        x_movdqa_ld(B, 1, XR(0));
        s_op(t, sat[size][sub][u], 0, 3);
        s_op(t, wrap[size][sub], 1, 3);
        s_qc(t);
    }
    s_st(t, d, 0, 0);
    return 1;
}
/* SQABS / SQNEG: abs/neg com volta; só MIN satura (→ MAX: MIN ^ tudo-1), QC pelas lanes MIN */
static int s_sqabsneg(T *t, int q, int size, int neg, int n, int d, int sc) {
    if ((size == 3 && !jit_g.sse41) || (!neg && size < 3 && !jit_g.ssse3)) return 0;
    if (sc || !q) x_movq_ld(B, 0, VO(n)); else s_ld(t, 0, n);
    if (sc) s_scmask(t, 0, size);
    s_const(t, 4, s_signbits[size]);
    x_movdqa_ld(B, 2, XR(0)); s_cmp(t, 1, size, 2, 4);   /* xmm2 = lane MIN */
    if (neg) { x_movdqa_ld(B, 1, XR(0)); s_zero(t, 0); s_op(t, size == 3 ? 0xFB : 0xF8 + (unsigned)size, 0, 1); }
    else if (size < 3) s_op38(t, 0x1C + (unsigned)size, 0, 0);
    else { x_movdqa_ld(B, 1, XR(0)); s_signmask(t, 1, 64); s_op(t, 0xEF, 0, 1); s_op(t, 0xFB, 0, 1); }
    x_movdqa_ld(B, 1, XR(0));                       /* com volta (para o QC) */
    s_op(t, 0xEF, 0, 2);
    s_qc(t);
    s_st(t, d, 0, q && !sc);
    return 1;
}
static int s_iabs(T *t, int q, int size, int n, int d, int scalar) {
    if (scalar) { if (size != 3) return 0; q = 0; }
    else if (size == 3 && !q) return 0;
    if (size < 3 && !jit_g.ssse3) return 0;
    if (scalar) x_movq_ld(B, 0, VO(n)); else s_ld(t, 0, n);
    if (size < 3) s_op38(t, 0x1C + (unsigned)size, 0, 0);
    else {
        x_movdqa_ld(B, 1, XR(0));
        s_signmask(t, 1, 64);
        s_op(t, 0xEF, 0, 1);
        s_op(t, 0xFB, 0, 1);
    }
    s_st(t, d, 0, q);
    return 1;
}

/* SCVTF/UCVTF de mesma largura (escalar SIMD e vetor). Só RN; u64 com bit 63 pelo dobro de n>>1. */
static int s_scvtf(T *t, int q, int u, int size, int n, int d, int scalar) {
    if (size & 2) return 0;
    int dbl = size & 1;
    if (!scalar && dbl && !q) return 0;
    int ne = scalar ? 1 : (q ? 128 : 64) / (dbl ? 64 : 32);
    fl_clobber(t);
    x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 3u << 22);
    slow_if(t, CC_NE);
    mx_clean(t);
    for (int e = 0; e < ne; e++) {
        s_elem(t, n, e, dbl ? 3 : 2);
        if (!u && !dbl) x_movsxd(B, XAX, XR(XAX));
        s_zero(t, 0);
        s_cvtsi_rax(t, dbl, u && dbl);
        if (dbl) x_movq_st(B, VOE(d, e * 8), 0);
        else x_movd_st(B, VOE(d, e * 4), 0);
    }
    if (scalar) { if (!dbl) x_mov_mi(B, 0, VOE(d, 4), 0); x_mov_mi(B, 1, VOE(d, 8), 0); }
    else if (!q) x_mov_mi(B, 1, VOE(d, 8), 0);
    xop2(B, 0, 0xAE, 3, XM(XSP, 0));
    ixc_if_pe(t);
    return 1;
}

/* mode: 0 par, 1 chão, 2 teto, 3 trunca, -1 = FPCR. FRINTN/M/P/Z/I não levantam IXC. */
static int s_frint_vec_x(T *t, int q, int size, int mode, int n, int d, int ixc);
static int s_frint_vec(T *t, int q, int size, int mode, int n, int d) { return s_frint_vec_x(t, q, size, mode, n, d, 0); }
static void s_fround(T *t, int dbl, int packed, int x, int mode);
/* ixc: bit 0 = FRINTX (o PE do round vira IXC); bits 8.. = 32/64 para FRINT32/FRINT64 (resultado
 * fora da faixa → interpretador) */
static int s_frint_vec_x(T *t, int q, int size, int mode, int n, int d, int ixc) {
    int lim = ixc >> 8;
    ixc &= 1;
    if (!jit_g.sse41) return 0;
    int dbl = size & 1;
    if (dbl && !q) return 0;
    int kind = dbl ? 3 : 2;
    fl_clobber(t);
    x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 1u << 24);
    slow_if(t, CC_NE);
    mx_clean(t);
    if (q) s_ld(t, 0, n); else x_movq_ld(B, 0, VO(n));
    if (mode < 0) s_round_fpcr(t, kind);
    else if (mode == 4) s_fround(t, dbl, 1, 0, 4);  /* FRINTA: empate longe do zero */
    else s_round_packed(t, kind, 0, 0, mode);
    if (lim) {                                      /* |r| >= 2^31 / 2^63: o ARM dá o mínimo e IOC */
        int ps = dbl ? XF_66 : 0, e = lim - 1;
        x_movdqa_ld(B, 1, XR(0));
        s_const(t, 2, dbl ? 0x7FFFFFFFFFFFFFFFull : 0x7FFFFFFF7FFFFFFFull); xop2(B, ps, 0x54, 1, XR(2));
        s_const(t, 2, dbl ? (a64_u64)(1023 + e) << 52 : ((a64_u64)(127 + e) << 23) * 0x100000001ull);
        xop2(B, ps, 0xC2, 1, XR(2)); xe8(B, 5);     /* cmpnlt: |r| >= limite (ou NaN) */
        xop2(B, XF_66, 0xD7, XAX, XR(1));
        x_test_ri(B, 0, XR(XAX), q ? 0xFFFF : 0xFF);
        slow_if(t, CC_NE);
    }
    xop2(B, 0, 0xAE, 3, XM(XSP, 0));
    x_test8_mi(B, XM(XSP, 0), 0x1F);
    slow_if(t, CC_NE);
    s_lanecheck(t, dbl, q);
    if (ixc) ixc_if_pe(t);
    s_st(t, d, 0, q);
    mx_reset(t);
    return 1;
}

static int s_fabsneg_vec(T *t, int q, int size, int neg, int n, int d) {
    if ((size & 1) && !q) return 0;
    int dbl = size & 1;
    s_ld(t, 0, n);
    if (neg) { s_const(t, 1, dbl ? 0x8000000000000000ull : 0x8000000080000000ull); s_op(t, 0xEF, 0, 1); }
    else { s_const(t, 1, dbl ? 0x7FFFFFFFFFFFFFFFull : 0x7FFFFFFF7FFFFFFFull); s_op(t, 0xDB, 0, 1); }
    s_st(t, d, 0, q);
    return 1;
}

/* FMAX/FMIN/FMAXNM/FMINNM numéricos. Qualquer NaN, ou FZ, vai ao interpretador.
 * Iguais: MAX faz AND (o +0 vence) e MIN faz OR (o -0 vence). */
static int s_fminmax(T *t, int dbl, int which, int n, int m, int d) {
    int ismin = which & 1;
    fl_clobber(t);
    x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 1u << 24);
    slow_if(t, CC_NE);
    if (dbl) { x_movq_ld(B, 0, VO(n)); x_movq_ld(B, 1, VO(m)); }
    else { x_movd_ld(B, 0, VO(n)); x_movd_ld(B, 1, VO(m)); }
    xop2(B, dbl ? XF_66 : 0, 0x2E, 0, XR(1));
    slow_if(t, CC_P);
    a64_u8 *jlt = x_jcc32(B, CC_B);
    a64_u8 *jeq = x_jcc32(B, CC_E);
    x_mov_rm(B, dbl, XAX, VO(ismin ? m : n));
    a64_u8 *jd1 = x_jmp32(B);
    if (!t->b.ovf) x_patch32(jlt, t->b.p);
    x_mov_rm(B, dbl, XAX, VO(ismin ? n : m));
    a64_u8 *jd2 = x_jmp32(B);
    if (!t->b.ovf) x_patch32(jeq, t->b.p);
    x_mov_rm(B, dbl, XAX, VO(n));
    x_mov_rm(B, dbl, XCX, VO(m));
    x_alu_rr(B, dbl, ismin ? A_OR : A_AND, XAX, XCX);
    if (!t->b.ovf) { x_patch32(jd1, t->b.p); x_patch32(jd2, t->b.p); }
    s_wsc_es(t, d, dbl);
    return 1;
}

/* FRINT escalar. opc 8..11 = N/P/M/Z, 12 = A, 14 = X (IXC), 15 = I (FPCR, sem IXC). */
static int s_frint_sc(T *t, int dbl, int opc, int n, int d) {
    if (!jit_g.sse41) return 0;
    static const int mode[4] = { 0, 2, 1, 3 };      /* N P M Z → par, teto, chão, trunca */
    int kind = dbl ? 1 : 0;
    fl_clobber(t);
    x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 1u << 24);
    slow_if(t, CC_NE);
    mx_clean(t);
    if (dbl) x_movq_ld(B, 0, VO(n)); else x_movd_ld(B, 0, VO(n));
    if (opc == 12) {
        /* FRINTA: trunca e soma ±1 onde |resto| >= 0,5 (s_fround, o mesmo do vetor). Somar 0,5 e arredondar
         * errava 2^52+1 / 2^23+1 e o zero com sinal; o resto é exato e o ±1 só entra onde muda. As lanes de
         * cima do xmm0 são zero (movd/movq), então as operações empacotadas do s_fround não levantam nada. */
        s_fround(t, dbl, 0, 0, 4);
    } else if (opc == 14 || opc == 15) s_round_fpcr(t, kind);
    else s_round_packed(t, kind, 0, 0, mode[opc - 8]);
    xop2(B, 0, 0xAE, 3, XM(XSP, 0));
    x_test8_mi(B, XM(XSP, 0), 0x1F);
    slow_if(t, CC_NE);
    if (dbl) xop2(B, XF_66 | XF_W, 0x7E, 0, XR(XAX)); else x_movd_st(B, XR(XAX), 0);
    x_mov_rr(B, dbl, XCX, XAX);
    x_shift_ri(B, dbl, S_SHL, XCX, 1);
    a64_u8 *jz = x_jcc32(B, CC_E);
    x_shift_ri(B, dbl, S_SHR, XCX, dbl ? 53 : 24);
    x_alu_ri(B, 0, A_CMP, XR(XCX), 1);
    a64_u8 *jlo = x_jcc32(B, CC_BE);
    x_alu_ri(B, 0, A_CMP, XR(XCX), dbl ? 0x7FF : 0xFF);
    a64_u8 *jhi = x_jcc32(B, CC_E);
    a64_u8 *jok = x_jmp32(B);
    if (!t->b.ovf) { x_patch32(jlo, t->b.p); x_patch32(jhi, t->b.p); }
    emit_slow_interp(t);
    if (!t->b.ovf) { x_patch32(jz, t->b.p); x_patch32(jok, t->b.p); }
    s_wsc_es(t, d, dbl);
    if (opc == 14) ixc_if_pe(t);
    mx_reset(t);
    return 1;
}

/* FCVT* de escalar FP para GPR. rmode 0..3 = N/P/M/Z; opc 4/5 com rmode 0 = FCVTAS/FCVTAU.
 * Fora da faixa, NaN, infinito e FZ vão ao interpretador, que satura e levanta IOC. */
/* fbits > 0: FCVTZS/FCVTZU de ponto fixo (só rmode 3). x * 2^fbits é exato (potência de 2; a faixa abaixo
 * já desconta fbits, então não estoura), e o truncamento dele é o FPToFixed do ARM, com o mesmo PE. */
static int s_fcvt_gpr(T *t, int dbl, int sf, int rmode, int opc, int n, int d, int fbits) {
    int u = opc & 1, away = opc >= 4;
    int bias = dbl ? 1023 : 127;
    int guard = (rmode == 3 && !away) ? 0 : 1;
    int lim = bias + (sf ? 62 - guard : (u ? 31 : 30) - guard) - fbits;
    int w64 = sf || u;
    fl_clobber(t);
    int hd = wx(t, d);
    x_mov_rm(B, dbl, XAX, VO(n));
    x_mov_rr(B, dbl, XCX, XAX);
    x_shift_ri(B, dbl, S_SHR, XCX, dbl ? 52 : 23);
    if (!u) x_alu_ri(B, 0, A_AND, XR(XCX), dbl ? 0x7FF : 0xFF);
    x_alu_ri(B, 0, A_CMP, XR(XCX), lim);
    slow_if(t, CC_A);
    x_test_ri(B, 0, XM(RCPU, OFF_FPCR), 1u << 24);
    slow_if(t, CC_NE);
    mx_clean(t);
    if (dbl) xop2(B, XF_66 | XF_W, 0x6E, 0, XR(XAX)); else x_movd_ld(B, 0, XR(XAX));
    if (fbits) {                                    /* xmm0 *= 2^fbits (exato) */
        x_mov_ri(B, XAX, dbl ? (a64_u64)(1023 + fbits) << 52 : (a64_u64)(127 + fbits) << 23);
        if (dbl) xop2(B, XF_66 | XF_W, 0x6E, 1, XR(XAX)); else x_movd_ld(B, 1, XR(XAX));
        xop2(B, dbl ? XF_F2 : XF_F3, 0x59, 0, XR(1));
    }
    if (away) {
        /* empate longe do zero: r = trunc(x); d = x - r é exato (|x| < 2^62 e, abaixo de 2^52/2^23,
         * x e r têm a mesma escala); |d| >= 0,5 leva r um passo para longe do zero. O truque
         * x ± 0,5 erra quando a soma arredonda (0,49999997f, 2^52 + 1). */
        int pf = dbl ? XF_F2 : XF_F3;
        xop2(B, pf | XF_W, 0x2C, XDX, XR(0));                      /* rdx = trunc(x) */
        xop2(B, pf | XF_W, 0x2A, 1, XR(XDX));                      /* xmm1 = r (exato) */
        xop2(B, dbl ? XF_66 : 0, 0x2E, 0, XR(1));
        x_setcc(B, CC_NE, XCX);                                    /* inexato: IXC */
        x_mov8_mr(B, XM(XSP, 0), XCX);
        xop2(B, pf, 0x5C, 0, XR(1));                               /* xmm0 = d */
        x_mov_ri(B, XAX, dbl ? 0x3fe0000000000000ull : 0x3f000000u);
        if (dbl) xop2(B, XF_66 | XF_W, 0x6E, 3, XR(XAX)); else x_movd_ld(B, 3, XR(XAX));
        xop2(B, dbl ? XF_66 : 0, 0x2F, 0, XR(3));                  /* comis d, 0,5 */
        a64_u8 *jlo = x_jcc8(B, CC_B);
        x_alu_ri(B, 1, A_ADD, XR(XDX), 1);
        x_patch8(jlo, t->b.p);
        x_mov_ri(B, XAX, dbl ? 0xbfe0000000000000ull : 0xbf000000u);
        if (dbl) xop2(B, XF_66 | XF_W, 0x6E, 3, XR(XAX)); else x_movd_ld(B, 3, XR(XAX));
        xop2(B, dbl ? XF_66 : 0, 0x2F, 3, XR(0));                  /* comis -0,5, d */
        a64_u8 *jhi = x_jcc8(B, CC_B);
        x_alu_ri(B, 1, A_SUB, XR(XDX), 1);
        x_patch8(jhi, t->b.p);
        x_mov_rr(B, sf, hd, XDX);
        x_test8_mi(B, XM(XSP, 0), 0xFF);
        a64_u8 *jz = x_jcc8(B, CC_E);
        x_alu_ri(B, 0, A_OR, XM(RCPU, OFF_FPSR), 0x10);
        x_patch8(jz, t->b.p);
        mx_reset(t);
        return 1;
    }
    /* rmode 3 trunca com cvtt (não depende do MXCSR). +inf/−inf passam o RC do MXCSR
     * para o cvt, porque o imediato do round* não é honrado em todo host. */
    if (rmode == 1 || rmode == 2) mx_set_rc(t, rmode == 1 ? 2 : 1);
    xop2(B, (dbl ? XF_F2 : XF_F3) | (w64 ? XF_W : 0), (rmode == 3 ? 0x2C : 0x2D), XDX, XR(0));
    xop2(B, 0, 0xAE, 3, XM(XSP, 0));
    ixc_if_pe(t);
    x_mov_rr(B, sf, hd, XDX);
    if (rmode == 1 || rmode == 2) mx_reset(t);
    return 1;
}

static int s_shift_scalar(T *t, a64_u32 w) {
    int u = (int)BIT(w, 29), immh = (int)BITS(w, 22, 19);
    if (!immh || BIT(w, 23)) return 0;
    if (BITS(w, 15, 11) == 0x0C || BITS(w, 15, 11) == 0x0E) {   /* SQSHLU / SQSHL / UQSHL escalares */
        int e = (immh & 8) ? 64 : (immh & 4) ? 32 : (immh & 2) ? 16 : 8;
        return s_qshl_imm(t, 0, u, (int)BITS(w, 15, 11), e, (int)BITS(w, 22, 16) - e, (int)BITS(w, 9, 5), (int)(w & 31), 1);
    }
    if (!(immh & 8)) return 0;
    int eb = 64;
    int hb = (int)BITS(w, 22, 16), op = (int)BITS(w, 15, 11);
    int n = (int)BITS(w, 9, 5), d = (int)(w & 31);
    int rsh = 2 * eb - hb, lsh = hb - eb;
    if (op == 0x00 || op == 0x02 || (op == 0x0A && !u)) {
        x_movq_ld(B, 0, VO(n));
        if (op == 0x0A) s_shimm(t, 0, eb, 0, lsh);
        else s_shimm(t, 0, eb, u ? 1 : 2, rsh);
        if (op == 0x02) { s_ld(t, 1, d); s_op(t, 0xD4, 0, 1); }
        s_st(t, d, 0, 0);
        return 1;
    }
    if (op == 0x04 || op == 0x06) {
        x_movq_ld(B, 0, VO(n));
        s_rshr(t, 0, eb, u ? 1 : 2, rsh);
        if (op == 0x06) { s_ld(t, 1, d); s_op(t, 0xD4, 0, 1); }
        s_st(t, d, 0, 0);
        return 1;
    }
    return 0;
}

/* Escalar AdvSIMD (op0 0x5/0x7): só o que tem forma de uma lane de 64, ou SCVTF da mesma largura. */
static int s_scalar_simd(T *t, a64_u32 w) {
    if ((w & 0xFFA0FC00) == 0x7EA0D400)             /* FABD Sd/Dd = |FSUB| (o resultado NaN vai ao lento) */
        return s_fp_x(t, 0x1E203800 | (BIT(w, 22) << 22) | (w & 0x001F03FF), 1);
    if (BIT(w, 24) && BIT(w, 10) && !BIT(w, 23) && BITS(w, 22, 19) != 0) return s_shift_scalar(t, w);
    if (!BIT(w, 24) && !BIT(w, 29) && BITS(w, 23, 21) == 0 && BITS(w, 15, 10) == 0x01) {   /* DUP (elemento → escalar) */
        int imm5 = (int)BITS(w, 20, 16), size = __builtin_ctz((unsigned)imm5 | 32);
        if (size > 3) return 0;
        fl_clobber(t);
        s_elem(t, (int)BITS(w, 9, 5), imm5 >> (size + 1), size);
        s_wsc_rax(t, (int)(w & 31));
        return 1;
    }
    if (BIT(w, 24) && !BIT(w, 10)) {                /* por elemento escalar: FMUL FMLA FMLS de S/D */
        int u = (int)BIT(w, 29), sz = (int)BIT(w, 22), op = (int)BITS(w, 15, 12), L = (int)BIT(w, 21), M = (int)BIT(w, 20);
        int H = (int)BIT(w, 11), rm = (int)BITS(w, 19, 16), n = (int)BITS(w, 9, 5), d = (int)(w & 31);
        if (BIT(w, 23) && !u && (op == 9 || op == 1 || op == 5) && !(sz && L)) {
            int lane = sz ? H : (H << 1) | L, m = (M << 4) | rm;
            return s_fpsc_elem(t, op == 9 ? 0 : op == 1 ? 1 : 2, sz, n, m, lane, d);
        }
        return 0;
    }
    if (BIT(w, 29) && !BIT(w, 23) && BITS(w, 21, 17) == 0x18 && BITS(w, 16, 12) == 0x0D && BITS(w, 11, 10) == 2)   /* FADDP escalar */
        return s_faddp_lo(t, (int)BIT(w, 22), 1, (int)BITS(w, 9, 5), 0, (int)(w & 31));
    if (BIT(w, 24)) return 0;           /* por elemento e deslocamento por imediato: o resto fica com o interpretador */
    if (BIT(w, 21) && BIT(w, 10)) {
        int size = (int)BITS(w, 23, 22), op = (int)BITS(w, 15, 11);
        if (op == 0x08 && size == 3)
            return s_shlreg(t, 0, (int)BIT(w, 29), 3, (int)BITS(w, 9, 5), (int)BITS(w, 20, 16), (int)(w & 31), 1);
        /* ADD SUB CMTST CMEQ CMGT CMHI CMGE CMHS de D: a forma vetorial com q = 0 */
        if (size == 3 && (op == 0x10 || op == 0x11 || op == 0x06 || op == 0x07))
            return s_three_same_x(t, w & ~((1u << 28) | (1u << 30)), 1);
        if (op == 0x01 || op == 0x05)               /* SQADD UQADD SQSUB UQSUB escalares */
            return s_qaddsub_sc(t, (int)BIT(w, 29), size, op == 0x05, (int)BITS(w, 9, 5), (int)BITS(w, 20, 16), (int)(w & 31));
        {   /* FCMEQ FCMGE FCMGT FACGE FACGT escalares de S/D */
            int u = (int)BIT(w, 29), a = size >> 1, n = (int)BITS(w, 9, 5), m = (int)BITS(w, 20, 16), d = (int)(w & 31);
            if (op == 0x1C && !(!u && a)) return s_fcmpv(t, 0, size & 1, !u ? 0 : a ? 2 : 1, 0, n, m, d, 1);
            if (op == 0x1D && u) return s_fcmpv(t, 0, size & 1, a ? 2 : 1, 1, n, m, d, 1);
        }
        return 0;
    }

    if (BIT(w, 21) && !BIT(w, 10) && BIT(w, 11) && BITS(w, 20, 17) == 0) {
        int size = (int)BITS(w, 23, 22), op = (int)BITS(w, 16, 12);
        int n = (int)BITS(w, 9, 5), d = (int)(w & 31), u = (int)BIT(w, 29);
        if (op == 0x0B && !u) return s_iabs(t, 0, size, n, d, 1);
        if (op == 0x1D && !(size & 2)) return s_scvtf(t, 0, u, size, n, d, 1);
        {                                           /* FCVT{N,P,M,Z,A}{S,U} escalares */
            int k = ((size >> 1) << 5) | op, mode = k == 0x1A ? 0 : k == 0x3A ? 1 : k == 0x1B ? 2 : k == 0x3B ? 3 : k == 0x1C ? 4 : -1;
            if (mode >= 0) return s_fcvt_vec(t, 0, size & 1, u, mode, n, d, 1);
        }
        if (op == 0x07) return s_sqabsneg(t, 0, size, u, n, d, 1);                      /* SQABS SQNEG escalares */
        if ((size & 2) && (op == 0x0C || op == 0x0D || (op == 0x0E && !u)))   /* FCMxx #0 escalares */
            return s_misc_x(t, w & ~((1u << 28) | (1u << 30)), 1);
        /* CMGT CMGE CMEQ CMLE CMLT #0 e NEG de D: a forma vetorial com q = 0 */
        if (size == 3 && (op == 0x08 || op == 0x09 || (op == 0x0A && !u) || (op == 0x0B && u)))
            return s_misc_x(t, w & ~((1u << 28) | (1u << 30)), 1);
        return 0;
    }
    return 0;
}

/* despacho: op0 = x111 (dados FP/SIMD) */
static int tr_simd(T *t, a64_u32 w) {
    if (((w >> 28) & 1) && !((w >> 30) & 1)) return s_fmov(t, w) || s_fcmp(t, w) || s_cvt(t, w) || s_fp(t, w); /* grupo FP escalar */
    unsigned op0 = w >> 28;
    if ((w & 0xFFFFFC00) == 0x5EF1B800) {           /* ADDP Dd, Vn.2D */
        int n = (int)BITS(w, 9, 5), d = (int)(w & 31);
        fl_clobber(t);
        x_mov_rm(B, 1, XAX, VO(n));
        x_alu_rm(B, 1, A_ADD, XAX, VOE(n, 8));
        s_wsc_rax(t, d);
        return 1;
    }
    if (op0 == 0xC) return s_crypto_c(t, w);
    if ((w & 0xFF000000) == 0x5E000000 &&            /* SHA1/SHA256 de 3 e de 2 registradores (op0 = 0101) */
        (s_sha1_3(t, w) || s_sha256h(t, w) || s_sha1h(t, w) || s_sha1su1(t, w) || s_sha256su0(t, w)))
        return 1;
    if ((op0 & 1) && !(op0 & 8)) return (op0 & 4) ? s_scalar_simd(t, w) : 0; /* escalar AdvSIMD */
    if (op0 & 8) return 0;
    if (BIT(w, 24)) {
        if (BIT(w, 10) && !BIT(w, 23) && BITS(w, 22, 19) == 0) return s_modimm(t, w);
        if (BIT(w, 10) && !BIT(w, 23)) return s_shift(t, w);
        if (!BIT(w, 10)) return s_indexed(t, w);
        return 0;
    }
    if (BIT(w, 21)) {
        if (BIT(w, 10)) return s_three_same(t, w);
        if (!BIT(w, 11)) return s_3diff(t, w);
        switch (BITS(w, 20, 17)) {
        case 0x0: return s_misc(t, w);
        case 0x8: return s_across(t, w);
        case 0xC:                                   /* 2misc FP16 (bit 22 = 1): FCMxx #0 */
            if (BIT(w, 22) && BIT(w, 23)) {
                int q = (int)BIT(w, 30), u = (int)BIT(w, 29), op = (int)BITS(w, 16, 12), n = (int)BITS(w, 9, 5), d = (int)(w & 31);
                if (op == 0x0C) return s_fcmp16(t, q, u ? 1 : 2, 0, n, 32, d);   /* FCMGE/FCMGT #0: 0 <= n, 0 < n */
                if (op == 0x0D) return s_fcmp16(t, q, u ? 3 : 0, 0, n, 32, d);   /* FCMLE/FCMEQ #0 */
                if (op == 0x0E && !u) return s_fcmp16(t, q, 4, 0, n, 32, d);     /* FCMLT #0 */
            }
            return 0;
        case 0x4:
            if (!(BITS(w, 31, 29) == 2 && BITS(w, 23, 22) == 0)) return 0;
            if (s_aes(t, w) || s_sha1h(t, w) || s_sha256su0(t, w)) return 1;
            return 0;
        default: return 0;
        }
    }
    if (BIT(w, 10)) {
        if (!BIT(w, 15) && BITS(w, 23, 21) == 0) return s_copy(t, w);
        if (!BIT(w, 28) && !BIT(w, 21) && BIT(w, 15) && BITS(w, 23, 22) == 2) {   /* 3same_extra: SDOT UDOT USDOT */
            int q = (int)BIT(w, 30), u = (int)BIT(w, 29), op = (int)BITS(w, 14, 11);
            int n = (int)BITS(w, 9, 5), m = (int)BITS(w, 20, 16), d = (int)(w & 31);
            if (op == 0x2) return s_dot(t, q, !u, !u, n, m, -1, d);
            if (op == 0x3 && !u) return s_dot(t, q, 0, 1, n, m, -1, d);
            return 0;
        }
        if (BIT(w, 22) && !BIT(w, 21) && !BIT(w, 15) && !BIT(w, 14)) {   /* FP half vetorial (3same; bit 15 = 1 é 3same_extra) */
            int q = (int)BIT(w, 30), u = (int)BIT(w, 29), a = (int)BIT(w, 23), op = (int)BITS(w, 13, 11);
            int lanes = q ? 8 : 4, n = (int)BITS(w, 9, 5), m = (int)BITS(w, 20, 16), d = (int)(w & 31);
            if (!u && op == 2) return s_f16(t, a ? 0x5C : 0x58, lanes, d, n, m);
            if (u && !a && op == 3) return s_f16(t, 0x59, lanes, d, n, m);
            if (u && !a && op == 7) return s_f16(t, 0x5E, lanes, d, n, m);
            if (u && a && op == 2) return s_f16x(t, 0x5C, lanes, d, n, m, 1);                  /* FABD */
            if (!u && !a && op == 3) return s_f16(t, 0x59, lanes, d, n, m);                    /* FMULX: 0 × inf dá IE */
            if (!u && (op == 0 || op == 6)) return s_fmaxmin16(t, q, a, n, m, d);              /* FMAXNM FMINNM FMAX FMIN */
            if (op == 4 && !(!u && a)) return s_fcmp16(t, q, !u ? 0 : a ? 2 : 1, 0, n, m, d);   /* FCMEQ FCMGE FCMGT */
            if (op == 5 && u) return s_fcmp16(t, q, a ? 2 : 1, 1, n, m, d);                  /* FACGE FACGT */
            return 0;
        }

        return 0;
    }
    if (!BIT(w, 21) && !BIT(w, 10) && !BIT(w, 15) && !BIT(w, 11) && !BIT(w, 29) && BITS(w, 23, 22) == 0 && s_sha256h(t, w))
        return 1;
    if (BIT(w, 15)) return 0;
    if (!BIT(w, 29)) return BIT(w, 11) ? s_perm(t, w) : s_tbl(t, w);
    return s_ext(t, w);
}
