/* mOS — teste de host dos recursos selados (userland/libsystem/secres_core.inc) contra o SecStaticCodeCheckValidity do
 * macOS (tools/secrestest_oraculo.c, ligado ao Security.framework).
 *   cc -O2 -DMOS_HOST_TEST -Itools -Ikernel/include tools/secrestest.c tools/secrestest_oraculo.c kernel/net/crypto.c \
 *      -framework Security -framework CoreFoundation -o /tmp/secrestest
 *   /tmp/secrestest <bundle|binário>...       (sem o oráculo: -DSEM_ORACULO, imprime só o resultado do mOS)
 *   /tmp/secrestest --task <exe> <status-hex> <ident>   (rs_task_status contra o SecTask do macOS)
 * Para cada caminho, confere o resultado do mOS com o do macOS em três modos: padrão, kSecCSDoNotValidateResources e
 * kSecCSStrictValidate|kSecCSCheckNestedCode. A validação do teste repete a de security.c: páginas e slots internos
 * do executável principal, Info.plist, o hash do CodeResources (-67023) e depois rs_verify. */
#include "tls_shim.h"
#include "crypto.h"
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#include "../userland/libsystem/seccode_core.inc"
#include "../userland/libsystem/secres_core.inc"
#include "../userland/libsystem/secreq_core.inc"

u64 timer_ticks(void) { return 0; }
int oraculo(const char *path, unsigned flags);
static int ok, falhas;

static u8 *h_slurp(void *u, const char *p, u64 *n) {
    (void)u;
    FILE *f = fopen(p, "rb");
    if (!f) return 0;
    struct stat st;
    if (fstat(fileno(f), &st) || !S_ISREG(st.st_mode)) { fclose(f); return 0; }
    u8 *b = malloc((size_t)st.st_size + 1);
    size_t l = fread(b, 1, (size_t)st.st_size, f);
    fclose(f);
    *n = l;
    return b;
}
static int h_kind(void *u, const char *p) {
    (void)u;
    struct stat st;
    if (lstat(p, &st)) return RS_K_NONE;
    return S_ISLNK(st.st_mode) ? RS_K_LINK : S_ISDIR(st.st_mode) ? RS_K_DIR : RS_K_FILE;
}
static int h_readlink(void *u, const char *p, char *b, u32 cap) { (void)u; return (int)readlink(p, b, cap); }
static int h_list(void *u, const char *d, char **names) {
    (void)u;
    DIR *dd = opendir(d);
    *names = 0;
    if (!dd) return -1;
    size_t cap = 4096, l = 0;
    char *o = malloc(cap);
    int n = 0;
    struct dirent *e;
    while ((e = readdir(dd))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        size_t k = strlen(e->d_name) + 1;
        if (l + k > cap) { cap = (l + k) * 2; o = realloc(o, cap); }
        memcpy(o + l, e->d_name, k);
        l += k;
        n++;
    }
    closedir(dd);
    *names = o;
    return n;
}

static int validar(const char *path, unsigned flags, int depth);

static int h_req_ok(void *u, const char *exe, const char *req) {
    (void)u;
    u64 n;
    u8 *b = h_slurp(0, exe, &n);
    if (!b) return 0;
    u8 blob[SR_MAX];
    const char *e = 0;
    u32 bl = sr_compile(req, (u32)strlen(req), blob, sizeof blob, &e);
    int r = 0;
    u32 ns = sc_fat_count(b, n);
    for (u32 i = 0; i < ns && bl && !r; i++) {
        u64 sl;
        const u8 *m = sc_fat_slice_at(b, n, i, &sl);
        sc_info o;
        if (!m || sc_parse(m, sl, &o) != SC_OK) continue;
        sr_ctx x;
        memset(&x, 0, sizeof x);
        x.ident = o.ident;
        x.cdhashes = o.cdhashes[0];
        x.ncdhash = o.ncdhash;
        x.platform = o.platform;
        r = sr_eval(blob, bl, &x) == 1;
    }
    free(b);
    return r;
}
static int g_depth;
static int h_deep(void *u, const char *p) { (void)u; return validar(p, 1u << 4, g_depth + 1); }

/* executável e base dos recursos de um bundle (ou o próprio binário, base vazia) */
static int resolver(const char *path, char *exe, char *base) {
    base[0] = 0;
    if (h_kind(0, path) == RS_K_FILE) { strcpy(exe, path); return 1; }
    rs_ctx c;
    rs_io io = {0, h_slurp, h_kind, h_readlink, h_list, 0, 0};
    memset(&c, 0, sizeof c);
    c.io = &io;
    if (!rs_nested_exe(&c, path, exe, 1200)) return 0;
    char d[1200];
    strcpy(d, exe);
    char *s = strrchr(d, '/');
    if (!s) return 0;
    *s = 0;
    s = strrchr(d, '/');
    if (s && !strcmp(s + 1, "MacOS")) *s = 0;
    strcpy(base, d);
    return 1;
}

static int slot_arq(const sc_info *o, u32 k, const char *p) {
    u64 n = 0;
    u8 *b = h_slurp(0, p, &n);
    int r = sc_check_slot(o, k, b, n);
    free(b);
    return r;
}

static int validar(const char *arg, unsigned flags, int depth) {
    if (depth > 8) return 0;
    char exe[1200], base[1200], path[1200];
    if (!realpath(arg, path)) return -67065;
    if (!resolver(path, exe, base)) return -67068;            /* errSecCSBadBundleFormat */
    u64 n;
    u8 *b = h_slurp(0, exe, &n);
    if (!b) return -67065;
    u64 sl;
#if defined(__aarch64__)
    const u8 *m = sc_fat_slice(b, n, 0x0100000cu, &sl);
#else
    const u8 *m = sc_fat_slice(b, n, 0x01000007u, &sl);
#endif
    if (!m) m = sc_fat_slice(b, n, 0, &sl);
    sc_info o;
    int r = m ? sc_parse(m, sl, &o) : SC_BAD;
    if (r == SC_UNSIGNED) { free(b); return -67062; }
    if (r != SC_OK) { free(b); return -67045; }
    int strict = (flags & ((1u << 4) | (1u << 3))) != 0;
    if (sc_check_pages(m, sl, &o) != -1 || !sc_check_internal(&o)) r = -67061;
    else if (strict && !sc_strict_layout(b, n)) r = RS_ERR_STRICT;
    else if (base[0]) {
        char p[1300];
        snprintf(p, sizeof p, "%s/Info.plist", base);
        if (h_kind(0, p) != RS_K_FILE) snprintf(p, sizeof p, "%s/Resources/Info.plist", base);
        if (!slot_arq(&o, SC_SLOT_INFO, p)) r = -67030;
        else if (!(flags & (1u << 2))) {
            snprintf(p, sizeof p, "%s/_CodeSignature/CodeResources", base);
            u64 cn = 0;
            u8 *cr = h_slurp(0, p, &cn);
            if (!sc_check_slot(&o, SC_SLOT_RES, cr, cn)) r = RS_ERR_DIR_FAILED;
            else if (cr) {
                rs_io io = {0, h_slurp, h_kind, h_readlink, h_list, h_req_ok, h_deep};
                const char *mainrel = exe + strlen(base) + 1;
                int sd = g_depth;
                g_depth = depth;
                r = rs_verify(cr, cn, base, mainrel, strict, &io);
                g_depth = sd;
                if (!r && strict) r = rs_strict_root(base, &io);
            }
            free(cr);
        }
    }
    free(b);
    return r;
}

/* casos do próprio leitor: regex e plist */
static void unidade(void) {
    static const struct { const char *re, *s; int m; } rx[] = {
        {"^(.*/)?\\.DS_Store$", ".DS_Store", 1}, {"^(.*/)?\\.DS_Store$", "a/b/.DS_Store", 1},
        {"^(.*/)?\\.DS_Store$", "a/b/x.DS_Store", 0}, {"^[^/]+$", "Info.plist", 1}, {"^[^/]+$", "a/b", 0},
        {".*\\.dSYM($|/)", "x/y.dSYM", 1}, {".*\\.dSYM($|/)", "x/y.dSYM/z", 1}, {".*\\.dSYM($|/)", "x/y.dSYMs", 0},
        {"^(Frameworks|SharedFrameworks|PlugIns|Plug-ins|XPCServices|Helpers|MacOS|Library/(Automator|Spotlight|LoginItems))/", "Library/Spotlight/a", 1},
        {"^(Frameworks|SharedFrameworks|PlugIns|Plug-ins|XPCServices|Helpers|MacOS|Library/(Automator|Spotlight|LoginItems))/", "Library/Other/a", 0},
        {"^(Frameworks|SharedFrameworks|PlugIns|Plug-ins|XPCServices|Helpers|MacOS|Library/(Automator|Spotlight|LoginItems))/", "MacOS/x", 1},
        {"^Resources/.*\\.lproj/locversion.plist$", "Resources/pt_BR.lproj/locversion.plist", 1},
        {"^Resources/.*\\.lproj/", "Resources/a/en.lproj/x", 1}, {"^Resources/.*\\.lproj/", "Resources/enlproj/x", 0},
        {"^.*", "", 1}, {"a+b?c*$", "xxaaac", 1}, {"a+b?c*$", "xxbc", 0}, {"(ab)+$", "ababab", 1}, {"^(ab)+$", "aba", 0},
        {"[a-c]x", "zzbx", 1}, {"[^a-c]x", "bx", 0}, {"\\d\\d", "a12", 1}, {"(a|)*b", "aab", 1}, {"(|a)+$", "aaa", 1},
    };
    for (unsigned i = 0; i < sizeof rx / sizeof rx[0]; i++) {
        rx_t *x = malloc(sizeof *x);
        int c = rx_comp(x, rx[i].re);
        int m = c && rx_search(x, rx[i].s);
        if (c && m == rx[i].m) ok++;
        else { falhas++; printf("FALHA: regex '%s' em '%s' = %d\n", rx[i].re, rx[i].s, m); }
        free(x);
    }
    static const char *ruins[] = {"(a", "a)", "[ab", "*a", "a\\"};
    for (unsigned i = 0; i < sizeof ruins / sizeof ruins[0]; i++) {
        rx_t *x = malloc(sizeof *x);
        if (!rx_comp(x, ruins[i])) ok++; else { falhas++; printf("FALHA: regex ruim '%s' compilou\n", ruins[i]); }
        free(x);
    }
    const char *pl = "<?xml version=\"1.0\"?>\n<!DOCTYPE plist>\n<plist version=\"1.0\"><dict><key>a&amp;b</key>"
                     "<string>x&lt;&#65;&#x42;</string><key>d</key><data>\n aGVs\nbG8=\n</data><key>w</key><real>1.5</real>"
                     "<key>e</key><dict/><key>t</key><true/><key>arr</key><array><integer>7</integer><false/></array>"
                     "</dict></plist>";
    rp_node *n = rp_parse((const u8 *)pl, strlen(pl));
    const rp_node *s = rp_get(n, "a&b"), *d = rp_get(n, "d"), *w = rp_get(n, "w"), *e = rp_get(n, "e"),
                  *a = rp_get(n, "arr");
    int bom = n && s && s->t == RP_STR && !strcmp(s->s, "x<AB") && d && d->t == RP_DATA && d->dn == 5 &&
              !memcmp(d->d, "hello", 5) && w && w->milli == 1500 && e && e->t == RP_DICT && !e->kid &&
              rp_true(n, "t") && a && a->t == RP_ARRAY && a->kid && a->kid->milli == 7000 && a->kid->next &&
              a->kid->next->t == RP_FALSE;
    if (bom) ok++; else { falhas++; printf("FALHA: plist XML\n"); }
    rp_free(n);
    const char *trunc = "<plist><dict><key>a</key><string>x</string>";
    n = rp_parse((const u8 *)trunc, strlen(trunc));
    if (!n) ok++; else { falhas++; printf("FALHA: plist truncado aceito\n"); }
    rp_free(n);
}

/* --task <exe> <status-hex> <ident>: o status e o identificador que o SecTask do macOS deu ao próprio processo */
static int modo_task(char **argv) {
    u64 n;
    u8 *b = h_slurp(0, argv[2], &n);
    if (!b) { printf("FALHA: não li %s\n", argv[2]); return 1; }
    u64 sl;
#if defined(__aarch64__)
    const u8 *m = sc_fat_slice(b, n, 0x0100000cu, &sl);
#else
    const u8 *m = sc_fat_slice(b, n, 0x01000007u, &sl);
#endif
    if (!m) m = sc_fat_slice(b, n, 0, &sl);
    sc_info o;
    int r = m ? sc_parse(m, sl, &o) : SC_BAD;
    u32 mac = (u32)strtoul(argv[3], 0, 16), meu = 0;
    if (r == SC_OK) meu = rs_task_status(&o, sc_check_pages(m, sl, &o) == -1 && sc_check_internal(&o));
    if ((meu & RS_CS_MASK) == (mac & RS_CS_MASK)) ok++;
    else { falhas++; printf("FALHA: %s: status mOS 0x%x, macOS 0x%x (máscara 0x%x)\n", argv[2], meu, mac, RS_CS_MASK); }
    const char *id = r == SC_OK ? o.ident : "(null)";
    if (!strcmp(id, argv[4])) ok++;
    else { falhas++; printf("FALHA: %s: identificador mOS %s, macOS %s\n", argv[2], id, argv[4]); }
    free(b);
    printf("secres sectask %s: %d ok, %d falha(s)\n", argv[2], ok, falhas);
    return falhas != 0;
}

int main(int argc, char **argv) {
    if (argc == 5 && !strcmp(argv[1], "--task")) return modo_task(argv);
    unidade();
    printf("secres unidade: %d ok, %d falha(s)\n", ok, falhas);
    int ok0 = ok, f0 = falhas;
    static const unsigned modos[] = {0, 1u << 2, (1u << 4) | (1u << 3)};
    for (int i = 1; i < argc; i++)
        for (int k = 0; k < 3; k++) {
            int meu = validar(argv[i], modos[k], 0);
#ifdef SEM_ORACULO
            printf("%d %s modo %d\n", meu, argv[i], k);
#else
            int mac = oraculo(argv[i], modos[k]);
            if (meu == mac) ok++;
            else { falhas++; printf("FALHA: %s modo %d: mOS %d, macOS %d\n", argv[i], k, meu, mac); }
#endif
        }
    printf("secres bundles (%d caminhos x 3 modos): %d ok, %d falha(s)\n", argc - 1, ok - ok0, falhas - f0);
    return falhas != 0;
}
