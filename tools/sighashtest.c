/* mOS — teste de host de sc_sig_hash_alg (seccert_core.inc), o SecCertificateGetSignatureHashAlgorithm.
 *   cc -O1 -w -DMOS_HOST_TEST -Itools -Ikernel/include tools/sighashtest.c kernel/net/crypto.c -o sighashtest
 *   ./sighashtest CERT.der   -> o número do SecSignatureHashAlgorithm
 * tools/sighashtest.sh gera certificados com o openssl (RSA, RSA-PSS, ECDSA, Ed25519) e confere. */
#include "tls_shim.h"
#include "crypto.h"
#include "x509.h"
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>

u64 timer_ticks(void) { return 0; }   /* rng_seed de crypto.c: não usado aqui */
int cx_snprintf(char *b, size_t n, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(b, n, f, a); va_end(a); return r; }

int CCCrypt(u32 op, u32 alg, u32 options, const void *key, size_t klen, const void *iv, const void *in, size_t inlen,
            void *out, size_t outcap, size_t *moved) {
    (void)op; (void)alg; (void)options; (void)key; (void)klen; (void)iv; (void)in; (void)inlen; (void)out; (void)outcap;
    if (moved) *moved = 0;
    return -4305;                                  /* não usado aqui */
}
#include "../userland/libsystem/seccert_core.inc"

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "uso: sighashtest CERT.der\n"); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }
    static u8 b[65536];
    size_t n = fread(b, 1, sizeof b, f);
    fclose(f);
    printf("%d\n", sc_sig_hash_alg(b, n));
    return 0;
}
