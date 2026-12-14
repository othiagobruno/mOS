/* mOS — teste de host do nome normalizado do certificado (sc_name_normalize em userland/libsystem/seccert_core.inc).
 *   cc -O2 -DMOS_HOST_TEST -Itools -Ikernel/include tools/secnormtest.c kernel/net/x509.c kernel/net/pk.c \
 *      kernel/net/crypto.c -o /tmp/secnormtest
 *   /tmp/secnormtest CERT.der
 * Imprime, uma por linha e no formato do oráculo de tools/secnormtest.sh (o Security.framework do macOS):
 *   nis/nss  SecCertificateCopyNormalizedIssuerSequence/SubjectSequence (= CopyNormalized*Content)
 *   gnic/gnsc SecCertificateGetNormalizedIssuerContent/SubjectContent (o conteúdo do SEQUENCE normalizado)
 *   is1/is256 SecCertificateCopyIssuerSHA1Digest/SHA256Digest (do emissor como está, com o cabeçalho) */
#include "tls_shim.h"
#include "crypto.h"
#include "x509.h"

u64 timer_ticks(void) { return 0; }
void rtc_now(datetime_t *dt) { memset(dt, 0, sizeof *dt); }
void rtc_now_utc(datetime_t *dt) { memset(dt, 0, sizeof *dt); }
int cx_snprintf(char *b, size_t n, const char *f, ...) { va_list a; va_start(a, f); int r = vsnprintf(b, n, f, a); va_end(a); return r; }
/* o PKCS#12 de seccert_core.inc chama o CCCrypt do libSystem; este teste não usa */
int CCCrypt(u32 op, u32 alg, u32 options, const void *key, size_t klen, const void *iv, const void *in, size_t inlen,
            void *out, size_t outcap, size_t *moved) {
    (void)op; (void)alg; (void)options; (void)key; (void)klen; (void)iv; (void)in; (void)inlen; (void)out; (void)outcap;
    if (moved) *moved = 0;
    return -4300;
}
#include "../userland/libsystem/seccert_core.inc"

static void hx(const char *t, const u8 *b, usize n) {
    printf("%s ", t);
    if (!b) { printf("NULL\n"); return; }
    for (usize i = 0; i < n; i++) printf("%02x", b[i]);
    printf("\n");
}
static void nome(const char *t, const char *tc, const u8 *name, u32 n) {
    sk_buf o = {0};
    if (sc_name_normalize(name, n, &o)) { hx(t, 0, 0); hx(tc, 0, 0); return; }
    hx(t, o.b, o.n);
    be_rd r = {o.b, o.b + o.n};
    const u8 *v;
    usize vn;
    if (be_expect(&r, 0x30, &v, &vn)) hx(tc, 0, 0); else hx(tc, v, vn);
    free(o.b);
}

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "uso: %s CERT.der\n", argv[0]); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 2;
    static u8 b[1 << 20];
    u32 n = (u32)fread(b, 1, sizeof b, f);
    fclose(f);
    x509_cert_t x;
    if (x509_parse(&x, b, n)) { printf("ruim\n"); return 1; }
    nome("nis", "gnic", x.issuer, x.issuer_len);
    nome("nss", "gnsc", x.subject, x.subject_len);
    u8 d1[20], d2[32];
    sha1(x.issuer, x.issuer_len, d1);
    sha256(x.issuer, x.issuer_len, d2);
    hx("is1", d1, 20);
    hx("is256", d2, 32);
    return 0;
}
