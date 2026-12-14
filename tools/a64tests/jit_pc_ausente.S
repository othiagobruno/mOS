/* frente JIT: desvio indireto para um endereço alinhado e sem página. O bloco sai para o despachante (JX_IND) e a
 * falta é a sonda do jit_loop lendo o pc novo, fora do código gerado: FAULT com pc = alvo, igual ao interpretador.
 * Com A64HOST_UNWIND=1 a falta passa pelo caminho do a64rt (a64_jit_unwind): o rsp guardado na entrada do último
 * bloco não vale mais aqui, e o desenrolar tem de recusar (antes, voltava ao g_exit com a pilha já reusada). */
    .text
    .globl main
main:
    mov x1, #5
    mov x2, #0
1:  add x2, x2, x1                /* alguns blocos antes da falta (laço com aresta para trás) */
    subs x1, x1, #1
    b.ne 1b
    mov x0, #0x1000               /* alinhado, abaixo de qualquer mapeamento do harness */
    br x0
