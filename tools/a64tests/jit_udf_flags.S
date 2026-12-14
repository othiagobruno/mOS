/* frente JIT: SUBS seguido de uma palavra SIMD não alocada (UDF) e de outro ADDS. A chamada leve conta como
 * nativa na vida das flags, então as flags do SUBS ficavam mortas e o UDF saía com o NZCV de antes. Agora a
 * palavra que dá UDF vai pelo fallback comum. Os dois motores imprimem o estado no UDF e o harness compara
 * (NZCV esperado: Z e C do SUBS). Achado pelo tools/a64fuzz_host.c com K=8 (semente 4242). */
    .text
    .globl main
main:
    mov x6, #5
    cmn xzr, xzr                /* NZCV = 0 antes */
    subs w16, w6, #5            /* Z = 1, C = 1 */
    .inst 0x7e21394b            /* não alocado: UDF */
    adds x6, x6, #1
    mov x0, #0
    ret
