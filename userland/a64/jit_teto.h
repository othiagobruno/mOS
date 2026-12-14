/*
 * mOS — tradutor arm64 (frente JIT): tamanho do cache de código, escolhido uma vez por processo (jit_init).
 * Teto = min(máximo da build, 1/4 da RAM livre no início), com piso de 8 MiB; o hash pc → bloco cresce com o cache.
 * Sem a leitura da RAM livre (livre = 0: harness sem a syscall), fica o máximo. Só aritmética: o teste de host
 * (tools/a64jit_teto_test.c) inclui este arquivo sozinho.
 */
#ifndef A64_JIT_TETO_H
#define A64_JIT_TETO_H

#define A64_JIT_PISO_MIB 8          /* o tamanho de antes do 14 dez. 2026: um processo arm64 sempre tem pelo menos isto */

/* MiB de código para 'livre' bytes de RAM livre e um máximo de 'max_mib' (A64_JIT_CODE_MIB) */
static inline unsigned long long a64_jit_teto_mib(unsigned long long livre, unsigned long long max_mib) {
    unsigned long long t = (livre >> 20) / 4;
    if (!livre || t > max_mib) t = max_mib;
    if (t < A64_JIT_PISO_MIB) t = A64_JIT_PISO_MIB < max_mib ? A64_JIT_PISO_MIB : max_mib;
    return t;
}

/* bits do hash pc → bloco: 16 até 64 MiB (o de antes), 17 com 128 MiB, 18 com 256 MiB ou mais. Com blocos de
 * ~128 B, dá até 8 blocos por balde com o cache cheio. */
static inline unsigned a64_jit_hash_bits(unsigned long long code_bytes) {
    unsigned b = 0;
    while (b < 63 && (code_bytes >> (b + 1))) b++;     /* log2 para baixo */
    b = b > 10 ? b - 10 : 0;
    return b < 16 ? 16 : b > 18 ? 18 : b;
}

#endif
