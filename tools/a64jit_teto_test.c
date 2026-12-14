/*
 * Teste de host do teto do cache de código do JIT arm64 (userland/a64/jit_teto.h): min(máximo, 1/4 da RAM livre),
 * piso de 8 MiB, hash proporcional. Roda pelo tools/a64host-testes.sh; sozinho:
 *   cc -O2 -Wall tools/a64jit_teto_test.c -o /tmp/a64jit_teto_test && /tmp/a64jit_teto_test
 */
#include <stdio.h>
#include "../userland/a64/jit_teto.h"

static int falhas, ok;
static void eq(const char *o, unsigned long long got, unsigned long long esp) {
    if (got == esp) { ok++; printf("ok %s = %llu\n", o, got); }
    else { falhas++; printf("FALHA %s = %llu, esperado %llu\n", o, got, esp); }
}
#define MIB(x) ((unsigned long long)(x) << 20)

int main(void) {
    /* teto: 1/4 da livre, até o máximo */
    eq("livre 4096 MiB, máx 256", a64_jit_teto_mib(MIB(4096), 256), 256);
    eq("livre 1024 MiB, máx 256", a64_jit_teto_mib(MIB(1024), 256), 256);
    eq("livre 1023 MiB, máx 256", a64_jit_teto_mib(MIB(1023), 256), 255);
    eq("livre 452 MiB (VM de 768)", a64_jit_teto_mib(MIB(452), 256), 113);
    eq("livre 190 MiB (VM de 512)", a64_jit_teto_mib(MIB(190), 256), 47);
    eq("livre 1 TiB, máx 64", a64_jit_teto_mib(MIB(1 << 20), 64), 64);
    /* piso */
    eq("livre 32 MiB: piso", a64_jit_teto_mib(MIB(32), 256), 8);
    eq("livre 33 MiB: piso", a64_jit_teto_mib(MIB(33), 256), 8);
    eq("livre 36 MiB", a64_jit_teto_mib(MIB(36), 256), 9);
    eq("livre 1 MiB: piso", a64_jit_teto_mib(MIB(1), 256), 8);
    eq("livre 100 KiB: piso", a64_jit_teto_mib(100 << 10, 256), 8);
    eq("máx 4 abaixo do piso", a64_jit_teto_mib(MIB(16), 4), 4);
    /* sem leitura (0) = o máximo */
    eq("livre desconhecida", a64_jit_teto_mib(0, 256), 256);
    /* hash: 16 bits até 64 MiB, 17 com 128, 18 com 256 ou mais */
    eq("hash 8 MiB", a64_jit_hash_bits(MIB(8)), 16);
    eq("hash 47 MiB", a64_jit_hash_bits(MIB(47)), 16);
    eq("hash 64 MiB", a64_jit_hash_bits(MIB(64)), 16);
    eq("hash 113 MiB", a64_jit_hash_bits(MIB(113)), 16);
    eq("hash 128 MiB", a64_jit_hash_bits(MIB(128)), 17);
    eq("hash 255 MiB", a64_jit_hash_bits(MIB(255)), 17);
    eq("hash 256 MiB", a64_jit_hash_bits(MIB(256)), 18);
    eq("hash 4 GiB", a64_jit_hash_bits(MIB(4096)), 18);
    eq("hash 16 KiB", a64_jit_hash_bits(16 << 10), 16);
    printf("a64jit_teto: %d/%d ok\n", ok, ok + falhas);
    return falhas ? 1 : 0;
}
