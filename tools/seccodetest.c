/* mOS — teste de host do leitor de assinatura de código (userland/libsystem/seccode_core.inc).
 *   gcc -O2 -DMOS_HOST_TEST -Itools -Ikernel/include tools/seccodetest.c kernel/net/crypto.c -o /tmp/seccodetest
 *   /tmp/seccodetest <macho> <cdhash-hex-esperado|-> <identificador|-> <times-de-cert|-> [adulterado]
 * O tools/seccodetest.sh assina binários com o codesign do macOS e passa aqui o que o `codesign -dvvv` mostrou;
 * o teste confere que o parser chega ao mesmo cdhash, identificador e número de certificados, que todas as
 * páginas batem, e que um byte trocado no código é achado na página certa. */
#include "tls_shim.h"
#include "crypto.h"
#include "../userland/libsystem/seccode_core.inc"

static int ok, falhas;
u64 timer_ticks(void) { return 0; }   /* o rng_seed de crypto.c pede; o teste não usa o RNG */
#define CHECK(c, ...) do { if (c) ok++; else { falhas++; printf("FALHA: " __VA_ARGS__); printf("\n"); } } while (0)

static u8 *ler(const char *p, u64 *n) {
    FILE *f = fopen(p, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long l = ftell(f);
    fseek(f, 0, SEEK_SET);
    u8 *b = malloc(l ? l : 1);
    if (fread(b, 1, l, f) != (size_t)l) { fclose(f); free(b); return 0; }
    fclose(f);
    *n = (u64)l;
    return b;
}

static void conta(void *ctx, const u8 *der, u32 n) { (void)der; if (n > 100) (*(int *)ctx)++; }

int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "uso: %s macho cdhash ident certs [adulterado]\n", argv[0]); return 2; }
    u64 n;
    u8 *b = ler(argv[1], &n);
    if (!b) { printf("FALHA: não li %s\n", argv[1]); return 1; }
    u32 fatias = sc_fat_count(b, n);
    CHECK(fatias >= 1, "%s não é Mach-O", argv[1]);
    int bateu_cdhash = 0;
    for (u32 i = 0; i < fatias; i++) {
        u32 cpu = sc_fat_cpu(b, n, i);
        u64 sl;
        const u8 *m = sc_fat_slice_at(b, n, i, &sl);
        CHECK(m != 0, "fatia %u de %s", i, argv[1]);
        if (!m) continue;
        sc_info o;
        int r = sc_parse(m, sl, &o);
        CHECK(r == SC_OK, "sc_parse(%s, fatia %u) = %d", argv[1], i, r);
        if (r != SC_OK) continue;
        CHECK(o.cputype == cpu, "cputype %x != %x", o.cputype, cpu);
        long pg = sc_check_pages(m, sl, &o);
        CHECK(pg == -1, "%s fatia %u: página %ld não bate", argv[1], i, pg);
        CHECK(sc_check_internal(&o), "%s fatia %u: requisitos/entitlements não batem com os slots", argv[1], i);
        if (strcmp(argv[3], "-")) CHECK(!strcmp(o.ident, argv[3]), "identificador '%s' != '%s'", o.ident, argv[3]);
        /* o codesign mostra o cdhash da fatia da máquina: uma das fatias tem de chegar a ele */
        char hx[41];
        for (int k = 0; k < 20; k++) sprintf(hx + 2 * k, "%02x", o.cdhash[k]);
        if (!strcmp(hx, argv[2])) bateu_cdhash = 1;
        if (strcmp(argv[4], "-")) {
            int c = 0;
            if (o.cms) sc_cms_certs(o.cms, o.cmslen, conta, &c);
            CHECK(c == atoi(argv[4]), "%d certificados no CMS, o codesign mostrou %s", c, argv[4]);
        }
        if (argc > 5 && i == 0) {
            /* troca um byte numa página no meio do código: a conferência tem de achar essa página */
            u64 page = o.page_shift ? 1ull << o.page_shift : sc_limit(&o);
            u64 alvo = sc_limit(&o) / 2;
            u8 *mm = (u8 *)m;
            mm[alvo] ^= 0x5a;
            long p2 = sc_check_pages(m, sl, &o);
            CHECK(p2 == (long)(alvo / page), "byte trocado em %llu: página %ld, esperava %llu", (unsigned long long)alvo,
                  p2, (unsigned long long)(alvo / page));
            mm[alvo] ^= 0x5a;
            /* um CodeDirectory adulterado muda o cdhash e não é aceito com hash de slot errado */
            u8 antes[20];
            memcpy(antes, o.cdhash, 20);
            ((u8 *)o.cd)[o.ident_off] ^= 1;
            sc_info o2;
            CHECK(sc_parse(m, sl, &o2) == SC_OK && memcmp(o2.cdhash, antes, 20), "cdhash não mudou com o CD adulterado");
            ((u8 *)o.cd)[o.ident_off] ^= 1;
        }
    }
    if (strcmp(argv[2], "-")) CHECK(bateu_cdhash, "nenhuma fatia de %s tem o cdhash %s", argv[1], argv[2]);
    /* entradas ruins: não pode ler fora do buffer */
    u8 lixo[64] = {0xcf, 0xfa, 0xed, 0xfe};
    sc_info o;
    CHECK(sc_parse(lixo, sizeof lixo, &o) != SC_OK, "Mach-O vazio aceito");
    lixo[16] = 1; lixo[20] = 200;
    CHECK(sc_parse(lixo, sizeof lixo, &o) == SC_BAD, "sizeofcmds fora do arquivo aceito");
    printf("seccode %s: %d ok, %d falha(s)\n", argv[1], ok, falhas);
    return falhas ? 1 : 0;
}
