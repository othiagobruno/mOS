/* mOS — teste de host da linguagem de requisitos (userland/libsystem/secreq_core.inc) e da conferência do CMS
 * (userland/libsystem/sectrust_cms.inc), contra o csreq e o codesign do macOS (o tools/secreqtest.sh gera os
 * valores esperados).
 *   cc -O2 -DMOS_HOST_TEST -Itools -Ikernel/include tools/secreqtest.c kernel/net/x509.c kernel/net/pk.c \
 *      kernel/net/crypto.c -framework CoreFoundation -o /tmp/secreqtest
 * Modos:
 *   secreqtest lang <lista> <dir>        cada linha da lista é um requisito; <dir>/N.bin é o `csreq -b` (ausente =
 *                                         o csreq recusou) e <dir>/N.txt o `csreq -t` do .bin. Confere os bytes do
 *                                         compilador e o texto do descompilador.
 *   secreqtest eval <macho> <bundle|-> <lista> <esperado> <dr|->
 *                                         confere o CMS e a cadeia, avalia cada requisito da lista e compara com o
 *                                         SIM/NAO do `codesign -v -R=...`; dr = a linha "designated => ..." do
 *                                         `codesign -d -r-`. Também adultera o CodeDirectory e a assinatura.
 * Saída: "secreq <caso>: N ok, M falha(s)". */
#include "tls_shim.h"
#include "crypto.h"
#include "x509.h"
#include "../userland/libsystem/seccode_core.inc"
#include "../userland/libsystem/secreq_core.inc"
#include "../userland/libsystem/sectrust_cms.inc"
#ifdef __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#endif

static int ok, falhas;
u64 timer_ticks(void) { return 0; }
void rtc_now(datetime_t *dt) { memset(dt, 0, sizeof *dt); }
void rtc_now_utc(datetime_t *dt) { memset(dt, 0, sizeof *dt); }
#define CHECK(c, ...) do { if (c) ok++; else { falhas++; printf("FALHA: " __VA_ARGS__); printf("\n"); } } while (0)

static u8 *ler(const char *p, u64 *n) {
    FILE *f = fopen(p, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long l = ftell(f);
    fseek(f, 0, SEEK_SET);
    u8 *b = malloc(l ? l + 1 : 1);
    if (fread(b, 1, l, f) != (size_t)l) { fclose(f); free(b); return 0; }
    fclose(f);
    b[l] = 0;
    *n = (u64)l;
    return b;
}

/* as linhas da lista (sem o \n) */
static int linhas(const char *p, char ***out) {
    u64 n;
    char *b = (char *)ler(p, &n);
    if (!b) return 0;
    int k = 0, cap = 16;
    char **v = malloc(sizeof(char *) * cap);
    for (char *s = b; *s;) {
        char *e = strchr(s, '\n');
        if (e) *e = 0;
        if (k == cap) v = realloc(v, sizeof(char *) * (cap *= 2));
        v[k++] = s;
        if (!e) break;
        s = e + 1;
    }
    *out = v;
    return k;
}

static int modo_lang(const char *lista, const char *dir) {
    char **rs;
    int n = linhas(lista, &rs);
    for (int i = 0; i < n; i++) {
        char p[1024];
        u64 bn = 0, tn = 0;
        snprintf(p, sizeof p, "%s/%d.bin", dir, i);
        u8 *esp = ler(p, &bn);
        snprintf(p, sizeof p, "%s/%d.txt", dir, i);
        char *txt = (char *)ler(p, &tn);
        u8 out[SR_MAX];
        const char *err = 0;
        u32 l = sr_compile(rs[i], (u32)strlen(rs[i]), out, sizeof out, &err);
        if (!esp) CHECK(l == 0, "[%s] o csreq recusou e o mOS compilou", rs[i]);
        else {
            CHECK(l == bn && !memcmp(out, esp, bn), "[%s] bytes diferentes do csreq (%u x %llu; %s)", rs[i], l,
                  (unsigned long long)bn, err ? err : "");
            if (txt) {
                while (tn && (txt[tn - 1] == '\n')) txt[--tn] = 0;
                char d[SR_MAX];
                u32 dl = sr_decompile(esp, (u32)bn, d, sizeof d);
                while (dl && d[dl - 1] == '\n') d[--dl] = 0;
                CHECK(dl && !strcmp(d, txt), "[%s] descompilado '%s' != csreq '%s'", rs[i], d, txt);
            }
        }
        free(esp);
        free(txt);
    }
    printf("secreq linguagem (%d requisitos): %d ok, %d falha(s)\n", n, ok, falhas);
    return falhas != 0;
}

#ifdef __APPLE__
static CFDictionaryRef g_info, g_ents;

static CFDictionaryRef plist_de(const u8 *b, u64 n) {
    CFDataRef d = CFDataCreate(0, b, (CFIndex)n);
    CFPropertyListRef pl = CFPropertyListCreateWithData(0, d, 0, 0, 0);
    CFRelease(d);
    if (pl && CFGetTypeID(pl) != CFDictionaryGetTypeID()) { CFRelease(pl); pl = 0; }
    return pl;
}
static int casa_valor(CFTypeRef v, const sr_match *m) {
    if (CFGetTypeID(v) == CFStringGetTypeID()) {
        char s[2048];
        if (!CFStringGetCString(v, s, sizeof s, kCFStringEncodingUTF8)) return 0;
        return sr_match_str(m, (const u8 *)s, (u32)strlen(s));
    }
    if (CFGetTypeID(v) == CFArrayGetTypeID()) {
        for (CFIndex i = 0; i < CFArrayGetCount(v); i++) if (casa_valor(CFArrayGetValueAtIndex(v, i), m)) return 1;
    }
    return 0;
}
static int lookup(void *u, int which, const char *key, const sr_match *m) {
    (void)u;
    CFDictionaryRef d = which ? g_ents : g_info;
    if (!d) return -1;
    CFStringRef k = CFStringCreateWithCString(0, key, kCFStringEncodingUTF8);
    CFTypeRef v = CFDictionaryGetValue(d, k);
    CFRelease(k);
    if (!v) return -1;
    return casa_valor(v, m);
}
#endif
static int confiavel(void *u, const u8 *der, u32 n) { (void)u; return cms_is_apple_root(der, n); }

static int modo_eval(int argc, char **argv) {
    const char *bin = argv[2], *bundle = argv[3];
    u64 n;
    u8 *b = ler(bin, &n);
    if (!b) { printf("FALHA: não li %s\n", bin); return 1; }
    u64 sl;
    const u8 *m = sc_fat_slice(b, n, 0x01000007u, &sl);
    if (!m) m = sc_fat_slice(b, n, 0, &sl);
    sc_info o;
    CHECK(m && sc_parse(m, sl, &o) == SC_OK, "%s: sc_parse", bin);
    if (!m) return 1;
    const u8 *chain[CMS_MAX_CERTS];
    u32 lens[CMS_MAX_CERTS], nc = 0;
    int cr = CMS_OK;
    if (o.cms && o.cmslen) {
        cr = cms_verify(o.cms, o.cmslen, o.cd0, o.cd0len, chain, lens, CMS_MAX_CERTS, &nc);
        CHECK(cr == CMS_OK, "%s: cms_verify = %d", bin, cr);
        CHECK(nc >= 2, "%s: cadeia com %u certificados", bin, nc);
        /* adulterações: um byte do CodeDirectory (messageDigest) e um byte da assinatura */
        u8 *cd = malloc(o.cd0len);
        memcpy(cd, o.cd0, o.cd0len);
        cd[o.cd0len / 2] ^= 1;
        u32 nc2, lens2[CMS_MAX_CERTS];
        const u8 *chain2[CMS_MAX_CERTS];
        CHECK(cms_verify(o.cms, o.cmslen, cd, o.cd0len, chain2, lens2, CMS_MAX_CERTS, &nc2) == CMS_E_DIGEST,
              "%s: CodeDirectory adulterado não reprovou", bin);
        free(cd);
        /* o OID do contentType (atributo assinado; todo SignerInfo do codesign tem): a assinatura tem de reprovar */
        static const u8 st[] = {0x06, 0x09, 0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x09, 0x03, 0x31, 0x0b, 0x06, 0x09};
        u8 *cm = malloc(o.cmslen);
        memcpy(cm, o.cms, o.cmslen);
        int achou = 0;
        for (u32 i = 0; i + sizeof st + 8 < o.cmslen; i++)
            if (!memcmp(cm + i, st, sizeof st)) { cm[i + sizeof st + 8] ^= 1; achou = 1; break; }
        CHECK(achou, "%s: contentType não achado no CMS", bin);
        CHECK(cms_verify(cm, o.cmslen, o.cd0, o.cd0len, chain2, lens2, CMS_MAX_CERTS, &nc2) == CMS_E_SIG,
              "%s: atributo assinado adulterado não reprovou", bin);
        /* um dígito da validade da folha: a assinatura do intermediário sobre ela tem de reprovar */
        memcpy(cm, o.cms, o.cmslen);
        u32 off = (u32)(chain[0] - o.cms);
        achou = 0;
        for (u32 i = off; i + 15 < off + lens[0]; i++)
            if (cm[i] == 0x17 && cm[i + 1] == 0x0d && cm[i + 14] == 'Z') { cm[i + 13] ^= 1; achou = 1; break; }
        CHECK(achou, "%s: validade da folha não achada", bin);
        CHECK(cms_verify(cm, o.cmslen, o.cd0, o.cd0len, chain2, lens2, CMS_MAX_CERTS, &nc2) == CMS_E_CHAIN,
              "%s: folha adulterada não reprovou a cadeia", bin);
        free(cm);
        cr = cms_verify(o.cms, o.cmslen, o.cd0, o.cd0len, chain, lens, CMS_MAX_CERTS, &nc);
    }
    sr_ctx c;
    memset(&c, 0, sizeof c);
    c.ident = o.ident;
    c.cdhashes = o.cdhashes[0];
    c.ncdhash = o.ncdhash;
    c.platform = o.platform;
    if (cr == CMS_OK && nc) { c.certs = chain; c.certlens = lens; c.ncerts = nc; }
    c.trusted = confiavel;
#ifdef __APPLE__
    c.lookup = lookup;
    if (strcmp(bundle, "-")) {
        char p[1200];
        snprintf(p, sizeof p, "%s/Contents/Info.plist", bundle);
        u64 pn;
        u8 *pb = ler(p, &pn);
        if (pb) { g_info = plist_de(pb, pn); free(pb); }
    }
    if (o.ents && o.entslen > 8) g_ents = plist_de(o.ents + 8, o.entslen - 8);
#endif
    char **rs, **es;
    int nr = linhas(argv[4], &rs), ne = linhas(argv[5], &es);
    CHECK(nr == ne, "%d requisitos e %d respostas", nr, ne);
    for (int i = 0; i < nr && i < ne; i++) {
        u8 blob[SR_MAX];
        const char *err;
        u32 l = sr_compile(rs[i], (u32)strlen(rs[i]), blob, sizeof blob, &err);
        int esperado = !strcmp(es[i], "SIM");
        if (!l) { CHECK(!esperado, "[%s] não compilou (%s) e o codesign aceitou", rs[i], err); continue; }
        int v = sr_eval(blob, l, &c);
        CHECK(v == esperado, "%s: [%s] = %d, codesign %s", bin, rs[i], v, es[i]);
    }
    /* o requisito designado da própria assinatura, descompilado, e satisfeito pelo próprio código */
    if (argc > 6 && strcmp(argv[6], "-")) {
        char t[SR_MAX];
        u32 rn = 0;
        const u8 *dr = o.reqs ? sr_set_find(o.reqs, o.reqslen, 3, &rn) : 0;
        if (dr) {
            sr_out w = {t, 0, sizeof t, 0};
            sr_s(&w, "designated => ");
            CHECK(sr_decompile_req(dr, rn, &w), "%s: DR não descompilou", bin);
            CHECK(sr_eval(dr, rn, &c) == 1, "%s: o código não satisfaz o próprio DR", bin);
        } else {
            u32 k = sr_implicit_dr(&c, o.team, t + 14, sizeof t - 14);
            memcpy(t, "designated => ", 14);
            t[14 + k] = 0;
            /* o codesign marca o implícito com "# " */
        }
        const char *want = argv[6];
        if (!strncmp(want, "# ", 2)) want += 2;
        CHECK(!strcmp(t, want), "%s: DR '%s' != codesign '%s'", bin, t, want);
    }
    printf("secreq %s (%d requisitos, %u certificados): %d ok, %d falha(s)\n", bin, nr, c.ncerts, ok, falhas);
    return falhas != 0;
}

int main(int argc, char **argv) {
    if (argc >= 4 && !strcmp(argv[1], "lang")) return modo_lang(argv[2], argv[3]);
    if (argc >= 6 && !strcmp(argv[1], "eval")) return modo_eval(argc, argv);
    fprintf(stderr, "uso: %s lang <lista> <dir> | eval <macho> <bundle|-> <lista> <esperado> [dr]\n", argv[0]);
    return 2;
}
