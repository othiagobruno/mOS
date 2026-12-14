/* frente JIT: SQDMLAL por elemento de H entre um ADCS e um CSET. O operando por elemento é replicado com imul
 * (s_ld_m), que muda CF/OF do x86 enquanto o NZCV do ADCS ainda estava no EFLAGS sem cópia na memória: o CSET
 * lia C e V errados. Lane 0x8000 faz o imul estourar (CF = OF = 1). Achado pelo tools/a64fuzz_host.c com K=8. */
    .text
    .globl main
main:
    mov w9, #0x8000
    dup v1.8h, w9               /* v1.h[1] = 0x8000 */
    movi v18.2d, #0
    movi v13.2d, #0
    mov w2, #-1
    mov w21, #1
    cmp x0, x0                  /* C = 1 */
    adcs w8, w2, w21            /* -1 + 1 + 1 = 1: N = 0, Z = 0, C = 1, V = 0 */
    sqdmlal v13.4s, v18.4h, v1.h[1]
    cset w10, cs
    cset w11, vs
    cset w12, eq
    cset w13, mi
    cmp w10, #1
    b.ne 1f
    orr w11, w11, w12
    orr w11, w11, w13
    cbnz w11, 1f
    mov x0, #0
    ret
1:  mov x0, #1
    ret
