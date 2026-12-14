/* mOS — teste de host do SecTrust da cadeia da assinatura de código: userland/libsystem/sectrust.c inteiro
 * (cx_sectrust_eval com a raiz da Apple vinda da própria cadeia, cx_seccms_verify, cx_sectrust_is_root), contra o
 * `security verify-cert -p basic` do macOS (o tools/secreqtest.sh passa o resultado esperado).
 *   cc -O2 -Itools -Ikernel/include tools/secreqtrust.c kernel/net/pk.c kernel/net/crypto.c -o /tmp/secreqtrust
 *   /tmp/secreqtrust <macho> <dir-para-os-certificados> [esperado: 0 confiável | 1 não]
 * Sem o esperado, só grava os certificados da cadeia (dir/0.der, 1.der...) para o script passar ao security. */
#include "tls_shim.h"
#include "../userland/libsystem/sectrust.c"
#include "../userland/libsystem/seccode_core.inc"

u64 timer_ticks(void) { return 0; }
void rtc_now(datetime_t *dt) { memset(dt, 0, sizeof *dt); }
void rtc_now_utc(datetime_t *dt) { memset(dt, 0, sizeof *dt); }
long cx_syscall(long n, long a, long b, long c, long d, long e) { (void)n; (void)a; (void)b; (void)c; (void)d; (void)e; return 0; }

int main(int argc, char **argv) {
    if (argc < 3) return 2;
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 2;
    fseek(f, 0, SEEK_END);
    long l = ftell(f);
    fseek(f, 0, SEEK_SET);
    u8 *b = malloc(l);
    if (fread(b, 1, l, f) != (size_t)l) return 2;
    fclose(f);
    u64 sl;
    const u8 *m = sc_fat_slice(b, (u64)l, 0x01000007u, &sl);
    if (!m) m = sc_fat_slice(b, (u64)l, 0, &sl);
    sc_info o;
    if (!m || sc_parse(m, sl, &o) != SC_OK || !o.cms) { printf("secreq sectrust %s: sem CMS\n", argv[1]); return 1; }
    const u8 *ch[16];
    unsigned ln[16], n = 0;
    int ok = 0, falhas = 0;
    int e = cx_seccms_verify(o.cms, o.cmslen, o.cd0, o.cd0len, ch, ln, 16, &n);
    if (e || n < 2) { printf("FALHA: cx_seccms_verify = %d (%u certificados)\n", e, n); falhas++; }
    else ok++;
    if (argc < 4) {
        for (unsigned i = 0; i < n; i++) {
            char p[1024];
            snprintf(p, sizeof p, "%s/%u.der", argv[2], i);
            FILE *g = fopen(p, "wb");
            if (g) { fwrite(ch[i], 1, ln[i], g); fclose(g); }
        }
        return falhas != 0;
    }
    int want = atoi(argv[3]);
    char err[200];
    int r = cx_sectrust_eval((const u8 *const *)ch, (const u32 *)ln, n, 0, 0, 0, 1, 0, 0, -1, err, sizeof err);
    if ((r == 0) == (want == 0)) ok++;
    else { printf("FALHA: %s: cx_sectrust_eval = %d (%s), security verify-cert = %d\n", argv[1], r, err, want); falhas++; }
    /* sem o sistema (só âncoras do app, nenhuma dada): a raiz da cadeia não vale */
    r = cx_sectrust_eval((const u8 *const *)ch, (const u32 *)ln, n, 0, 0, 0, 0, 0, 0, -1, err, sizeof err);
    if (r != 0) ok++;
    else { printf("FALHA: %s: confiou sem âncora nenhuma\n", argv[1]); falhas++; }
    /* a raiz é reconhecida como do sistema; a folha não */
    if (cx_sectrust_is_root(ch[n - 1], ln[n - 1]) && !cx_sectrust_is_root(ch[0], ln[0])) ok++;
    else { printf("FALHA: %s: cx_sectrust_is_root\n", argv[1]); falhas++; }
    printf("secreq sectrust %s (%u certificados): %d ok, %d falha(s)\n", argv[1], n, ok, falhas);
    return falhas != 0;
}
