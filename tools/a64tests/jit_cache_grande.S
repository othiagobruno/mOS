/* Cache de código maior que o de antes (8 MiB): 120 000 blocos distintos em cadeia (add + b), percorridos duas
 * vezes. O VS Code arm64 traduzia ~1 900 blocos por segundo e esvaziava o cache a cada ~10 s (perfil por amostragem,
 * docs/tradutor-arm64.md). A cadeia gera mais de 8 MiB de código do host; com o cache de 8 MiB a segunda volta
 * retraduz tudo depois de um esvaziamento. O a64host-testes.sh roda este teste também com A64JIT_STATS=1 e exige
 * "esvaziamentos=0". A saída é 0 se x0 = 2 * 120 000. */
    .text
    .globl main
main:
    stp x29, x30, [sp, #-16]!
    mov x0, #0
    mov x2, #2
1:
    .rept 120000
    add x0, x0, #1
    b 2f
2:
    .endr
    subs x2, x2, #1
    b.ne 1b
    movz x1, #0xd400
    movk x1, #0x3, lsl #16          /* 240 000 = 0x3a980 */
    movz x1, #0xa980
    movk x1, #0x3, lsl #16
    cmp x0, x1
    b.ne 9f
    mov x0, #1
    adr x1, okmsg
    mov x2, #3
    bl a64t_write
    mov x0, #0
    b 8f
9:  mov x0, #1
8:  ldp x29, x30, [sp], #16
    ret
okmsg: .ascii "ok\n"
