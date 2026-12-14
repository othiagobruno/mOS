/* mOS — codesign(1): assinatura ad-hoc, exibição e conferência de assinaturas de Mach-O, com a saída e os códigos
 * de saída do /usr/bin/codesign do macOS. O motor é userland/pkg/machosign.c.
 *   codesign -s - [-f] [-i id] [-o flags] [--entitlements arq] [--preserve-metadata=lista] [-v] arquivo...
 *   codesign -d [-v...] [-r-] [--entitlements -|:-] [--xml] [-a arq] arquivo...
 *   codesign -v [-v...] [--strict] [--deep] [-R req] arquivo...
 *   codesign --remove-signature arquivo...
 * O Homebrew chama "codesign --sign - --force --preserve-metadata=entitlements,requirements,flags,runtime" em todo
 * Mach-O que ele reescreve; o resultado aqui é o mesmo arquivo que o codesign do macOS grava (tools/codesign_test.sh).
 * Só a identidade "-" (ad-hoc): o mOS não tem certificados de assinatura, e outra identidade dá o erro da Apple
 * ("no identity found"). Bundle (.app/.framework): -d e -v olham o executável principal; assinar um bundle (que
 * exige o selo dos recursos em _CodeSignature/CodeResources) ainda não é feito e devolve erro. */
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../pkg/machosign.c"

#if defined(__aarch64__) || defined(__arm64__)
#define HOST_CPU MS_CPU_ARM64
#else
#define HOST_CPU MS_CPU_X86_64
#endif

static int verbose;

static ms_u8 *slurp(const char *p, ms_u64 *n) {
    FILE *f = fopen(p, "rb");
    if (!f) return NULL;
    size_t cap = 1 << 16, len = 0;
    ms_u8 *b = malloc(cap);
    for (;;) {
        if (len == cap) { cap *= 2; b = realloc(b, cap); }
        size_t r = fread(b + len, 1, cap - len, f);
        if (!r) break;
        len += r;
    }
    fclose(f);
    *n = len;
    return b;
}

/* grava num temporário ao lado e troca, mantendo o modo */
static int replace_file(const char *path, const ms_u8 *d, ms_u64 n) {
    struct stat st;
    mode_t mode = 0755;
    if (!stat(path, &st)) mode = st.st_mode & 07777;
    char tmp[PATH_MAX];
    snprintf(tmp, sizeof tmp, "%s.cstemp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) return -1;
    int ok = fwrite(d, 1, n, f) == n;
    if (fclose(f)) ok = 0;
    if (!ok) { unlink(tmp); return -1; }
    chmod(tmp, mode);
    if (rename(tmp, path)) { unlink(tmp); return -1; }
    return 0;
}

static const char *base_name(const char *p) {
    const char *s = strrchr(p, '/');
    return s ? s + 1 : p;
}

/* .app/.framework: o executável principal (Contents/MacOS/<CFBundleExecutable> ou o do framework) */
static int bundle_exec(const char *dir, char *out, size_t cap) {
    char plist[PATH_MAX];
    const char *layouts[][2] = {{"Contents/Info.plist", "Contents/MacOS/"}, {"Resources/Info.plist", ""}, {"Info.plist", ""}};
    for (size_t i = 0; i < sizeof layouts / sizeof layouts[0]; i++) {
        snprintf(plist, sizeof plist, "%s/%s", dir, layouts[i][0]);
        ms_u64 n;
        ms_u8 *p = slurp(plist, &n);
        if (!p) continue;
        const char *k = "<key>CFBundleExecutable</key>";
        char *exe = NULL;
        for (ms_u64 j = 0; j + strlen(k) <= n; j++) {
            if (memcmp(p + j, k, strlen(k))) continue;
            ms_x x = {(const char *)p + j + strlen(k), (const char *)p + n};
            char nm[32];
            ms_buf s = {0};
            if (ms_xtag(&x, nm, sizeof nm) == 1 && !strcmp(nm, "string") && !ms_xtext(&x, "string", &s)) { ms_put8(&s, 0); exe = (char *)s.p; }
            else free(s.p);
            break;
        }
        free(p);
        if (!exe) continue;
        snprintf(out, cap, "%s/%s%s", dir, layouts[i][1], exe);
        free(exe);
        return 0;
    }
    return -1;
}

static void flags_str(ms_u32 f, char *out, size_t cap) {
    static const struct { ms_u32 v; const char *n; } F[] = {
        {0x1, "host"}, {0x2, "adhoc"}, {0x100, "hard"}, {0x200, "kill"}, {0x400, "expires"}, {0x800, "restrict"},
        {0x1000, "enforcement"}, {0x2000, "library-validation"}, {0x10000, "runtime"}, {0x20000, "linker-signed"}};
    int k = snprintf(out, cap, "0x%x", f);
    int first = 1;
    for (size_t i = 0; i < sizeof F / sizeof F[0]; i++) {
        if (!(f & F[i].v)) continue;
        k += snprintf(out + k, cap - k, "%s%s", first ? "(" : ",", F[i].n);
        first = 0;
    }
    if (!first) snprintf(out + k, cap - k, ")");
}

static int parse_flags(const char *s, ms_u32 *out) {
    static const struct { const char *n; ms_u32 v; } F[] = {
        {"host", 0x1}, {"hard", 0x100}, {"kill", 0x200}, {"expires", 0x400}, {"restrict", 0x800},
        {"enforcement", 0x1000}, {"library", 0x2000}, {"library-validation", 0x2000}, {"runtime", 0x10000}};
    *out = 0;
    char buf[256];
    snprintf(buf, sizeof buf, "%s", s);
    for (char *t = strtok(buf, ","); t; t = strtok(NULL, ",")) {
        char *e;
        unsigned long v = strtoul(t, &e, 0);
        if (*t && !*e) { *out |= (ms_u32)v; continue; }
        size_t i;
        for (i = 0; i < sizeof F / sizeof F[0]; i++) if (!strcmp(t, F[i].n)) { *out |= F[i].v; break; }
        if (i == sizeof F / sizeof F[0]) return -1;
    }
    return 0;
}

static void hex(const ms_u8 *d, int n, char *out) {
    for (int i = 0; i < n; i++) { out[2 * i] = "0123456789abcdef"[d[i] >> 4]; out[2 * i + 1] = "0123456789abcdef"[d[i] & 15]; }
    out[2 * n] = 0;
}

static const char *arch_name_of(const ms_u8 *d, ms_u64 n) {
    if (n < 12) return "unknown";
    return ms_cpu_name((int)ms_le32(d + 4), (int)ms_le32(d + 8));
}

/* entitlements em DER -> o formato [Dict] do codesign -d --entitlements - */
static int der_len(const ms_u8 *p, const ms_u8 *e, ms_u64 *len, const ms_u8 **body) {
    if (p + 2 > e) return -1;
    ms_u8 l = p[1];
    const ms_u8 *q = p + 2;
    if (l < 0x80) *len = l;
    else {
        int k = l & 0x7f;
        if (k > 4 || q + k > e) return -1;
        *len = 0;
        while (k--) *len = *len << 8 | *q++;
    }
    if (q + *len > e) return -1;
    *body = q;
    return 0;
}
static int der_print(const ms_u8 *p, const ms_u8 *e, int ind, const ms_u8 **next) {
    ms_u64 len; const ms_u8 *b;
    if (der_len(p, e, &len, &b)) return -1;
    *next = b + len;
    for (int i = 0; i < ind; i++) putchar('\t');
    switch (p[0]) {
    case 0x01: printf("[Bool] %s\n", len && b[0] ? "true" : "false"); return 0;
    case 0x02: { long long v = len && (b[0] & 0x80) ? -1 : 0; for (ms_u64 i = 0; i < len; i++) v = v << 8 | b[i]; printf("[Int] %lld\n", v); return 0; }
    case 0x0c: printf("[String] %.*s\n", (int)len, b); return 0;
    case 0x30: {
        printf("[Array]\n");
        for (const ms_u8 *q = b; q < b + len;) if (der_print(q, b + len, ind + 1, &q)) return -1;
        return 0;
    }
    case 0xb0: {
        printf("[Dict]\n");
        for (const ms_u8 *q = b; q < b + len;) {
            ms_u64 pl; const ms_u8 *pb;
            if (q[0] != 0x30 || der_len(q, b + len, &pl, &pb)) return -1;
            ms_u64 kl; const ms_u8 *kb;
            if (pb[0] != 0x0c || der_len(pb, pb + pl, &kl, &kb)) return -1;
            for (int i = 0; i <= ind; i++) putchar('\t');
            printf("[Key] %.*s\n", (int)kl, kb);
            for (int i = 0; i <= ind; i++) putchar('\t');
            printf("[Value]\n");
            const ms_u8 *vn;
            if (der_print(kb + kl, pb + pl, ind + 2, &vn)) return -1;
            q = pb + pl;
        }
        return 0;
    }
    }
    printf("[?]\n");
    return 0;
}

/* a fatia que o -d/-v olha: -a, senão a da máquina, senão a primeira */
static int pick_slice(const ms_u8 *d, ms_u64 n, const char *arch, const ms_u8 **sd, ms_u64 *sn, char *fmt, size_t cap) {
    ms_arch a[16];
    int na = ms_fat(d, n, a, 16);
    if (na < 0) return -1;
    if (na == 0) {
        if (arch && strcmp(arch, arch_name_of(d, n))) return -2;
        *sd = d; *sn = n;
        snprintf(fmt, cap, "Mach-O thin (%s)", arch_name_of(d, n));
        return 0;
    }
    int k = snprintf(fmt, cap, "Mach-O universal (");
    for (int i = 0; i < na; i++) k += snprintf(fmt + k, cap - k, "%s%s", i ? " " : "", ms_cpu_name(a[i].cputype, a[i].cpusub));
    snprintf(fmt + k, cap - k, ")");
    int pick = -1, best = -1;
    for (int i = 0; i < na; i++) {
        const char *nm = ms_cpu_name(a[i].cputype, a[i].cpusub);
        if (arch) { if (!strcmp(nm, arch)) { pick = i; break; } continue; }
        if (a[i].cputype == HOST_CPU && (a[i].cpusub & 0xffffff) > best) { pick = i; best = a[i].cpusub & 0xffffff; }
    }
    if (pick < 0) { if (arch) return -2; pick = 0; }
    *sd = d + a[pick].off; *sn = a[pick].size;
    return 0;
}


static int target_path(const char *arg, char *exe, size_t cap) {
    struct stat st;
    if (stat(arg, &st)) return -1;
    if (S_ISDIR(st.st_mode)) return bundle_exec(arg, exe, cap) ? -2 : 1;
    snprintf(exe, cap, "%s", arg);
    return 0;
}

static int do_display(const char *arg, const char *arch, int reqs, const char *ents, int xml) {
    char exe[PATH_MAX], abspath[PATH_MAX];
    int t = target_path(arg, exe, sizeof exe);
    if (t == -1) { fprintf(stderr, "%s: No such file or directory\n", arg); return 1; }
    if (t == -2) { fprintf(stderr, "%s: bundle format unrecognized, invalid, or unsuitable\n", arg); return 1; }
    ms_u64 n;
    ms_u8 *d = slurp(exe, &n);
    if (!d) { fprintf(stderr, "%s: %s\n", arg, strerror(errno)); return 1; }
    const ms_u8 *sd; ms_u64 sn; char fmt[128];
    int r = pick_slice(d, n, arch, &sd, &sn, fmt, sizeof fmt);
    ms_info in;
    if (r == -2) { fprintf(stderr, "%s: A required architecture is not present in the binary\n", arg); free(d); return 1; }
    if (r || ms_check_thin(sd, sn, &in) || !in.signed_) {
        fprintf(stderr, "%s: code object is not signed at all\n", arg);
        free(d);
        return 1;
    }
    if (!realpath(exe, abspath)) snprintf(abspath, sizeof abspath, "%s", exe);
    fprintf(stderr, "Executable=%s\n", abspath);
    if (verbose >= 1) {
        char fs[128];
        flags_str(in.flags, fs, sizeof fs);
        fprintf(stderr, "Identifier=%s\nFormat=%s%s\n", in.ident, t == 1 ? "app bundle with " : "", fmt);
        fprintf(stderr, "CodeDirectory v=%x size=%u flags=%s hashes=%u+%u location=embedded\n", in.version, in.cdlen, fs, in.ncode, in.nspecial);
        if (verbose >= 4 && in.platform) fprintf(stderr, "VersionPlatform=%u\nVersionMin=%u\nVersionSDK=%u\n", in.platform, in.minos, in.sdk);
        char h[80];
        if (verbose >= 3) {
            fprintf(stderr, "Hash type=%s size=%d\n", in.htype == 1 ? "sha1" : "sha256", ms_hash_len(in.htype));
            char choices[64] = "";
            for (int i = 0; i < in.ncds; i++) {
                const char *nm = in.cdtypes[i] == 1 ? "sha1" : "sha256";
                hex(in.cdhashes[i], 20, h);
                fprintf(stderr, "CandidateCDHash %s=%s\n", nm, h);
                hex(in.cdhashes[i], ms_hash_len(in.cdtypes[i]), h);
                fprintf(stderr, "CandidateCDHashFull %s=%s\n", nm, h);
                snprintf(choices + strlen(choices), sizeof choices - strlen(choices), "%s%s", i ? "," : "", nm);
            }
            fprintf(stderr, "Hash choices=%s\n", choices);
            /* CMSDigest: SHA-256 do CodeDirectory principal (o do slot 0) */
            ms_macho m; ms_sb sb; ms_u8 cms[32];
            if (!ms_parse(sd, sn, &m) && !ms_superblob(sd, sn, &m, &sb) && ms_find(&sb, 0)) {
                const ms_blob *b = ms_find(&sb, 0);
                ms_hash(2, b->p, b->n, cms);
                hex(cms, 32, h);
                fprintf(stderr, "CMSDigest=%s\nCMSDigestType=2\n", h);
            }
            if (verbose >= 4) {
                fprintf(stderr, "Executable Segment base=%llu\nExecutable Segment limit=%llu\nExecutable Segment flags=0x%llx\n",
                        (unsigned long long)in.execbase, (unsigned long long)in.execlimit, (unsigned long long)in.execflags);
                fprintf(stderr, "Page size=%u\n", in.pshift ? 1u << in.pshift : 0);
            }
            hex(in.cdhash, 20, h);
            fprintf(stderr, "CDHash=%s\n", h);
        }
        fprintf(stderr, "Signature=%s\n", in.adhoc ? "adhoc" : "size=unknown");
        fprintf(stderr, "Info.plist=%s\n", in.info_bound ? "entries=?" : "not bound");
        fprintf(stderr, "TeamIdentifier=not set\n");
        if (in.flags & MS_CS_RUNTIME) fprintf(stderr, "Runtime Version=%u.%u.%u\n", in.runtime >> 16, (in.runtime >> 8) & 0xff, in.runtime & 0xff);
        fprintf(stderr, "Sealed Resources=none\n");
        if (in.reqlen) fprintf(stderr, "Internal requirements count=%u size=%u\n", in.reqcount, in.reqlen);
        else fprintf(stderr, "Internal requirements=none\n");
        if (verbose >= 2) fprintf(stderr, "Total signatures=1\nChosen signature=1\n");
    }
    if (reqs) {
        /* ad-hoc: o requisito designado é a lista dos cdhashes, os da fatia escolhida primeiro (como o macOS) */
        char h[48];
        printf("# designated => ");
        int first = 1;
        for (int i = 0; i < in.ncds; i++) { hex(in.cdhashes[i], 20, h); printf("%scdhash H\"%s\"", first ? "" : " or ", h); first = 0; }
        ms_arch a[16];
        int na = ms_fat(d, n, a, 16);
        for (int k = 0; k < na; k++) {
            if (d + a[k].off == sd) continue;
            ms_info o2;
            if (ms_check_thin(d + a[k].off, a[k].size, &o2) || !o2.signed_) continue;
            for (int i = 0; i < o2.ncds; i++) { hex(o2.cdhashes[i], 20, h); printf(" or cdhash H\"%s\"", h); }
        }
        printf("\n");
    }
    if (ents) {
        ms_macho m; ms_sb sb;
        if (!ms_parse(sd, sn, &m) && !ms_superblob(sd, sn, &m, &sb)) {
            const ms_blob *der = ms_find(&sb, 7), *x = ms_find(&sb, 5);
            if (xml || ents[0] == ':') {
                if (ents[0] == ':') fprintf(stderr, "warning: Specifying ':' in the path is deprecated and will not work in a future release\n");
                if (x) fwrite(x->p + 8, 1, x->n - 8, stdout);
            } else {
                ms_u8 *conv = NULL; ms_u32 cn = 0;
                const ms_u8 *p = NULL; ms_u32 pn = 0;
                if (der) { p = der->p; pn = der->n; }
                else if (x && (conv = ms_ent_der(x->p + 8, x->n - 8, &cn))) { p = conv; pn = cn; }
                if (p && pn > 8) {
                    ms_u64 len; const ms_u8 *b;
                    const ms_u8 *s = p + 8, *e = p + pn;
                    if (s[0] == 0x70 && !der_len(s, e, &len, &b) && b + 3 <= e && b[0] == 0x02) {
                        const ms_u8 *q = b + 2 + b[1], *nx;
                        if (q < b + len) der_print(q, b + len, 0, &nx);
                    }
                }
                free(conv);
            }
        }
    }
    free(d);
    return 0;
}

static int do_verify(const char *arg, const char *arch) {
    char exe[PATH_MAX];
    int t = target_path(arg, exe, sizeof exe);
    if (t == -1) { fprintf(stderr, "%s: No such file or directory\n", arg); return 1; }
    if (t == -2) { fprintf(stderr, "%s: bundle format unrecognized, invalid, or unsuitable\n", arg); return 1; }
    ms_u64 n;
    ms_u8 *d = slurp(exe, &n);
    if (!d) { fprintf(stderr, "%s: %s\n", arg, strerror(errno)); return 1; }
    ms_arch a[16];
    int na = ms_fat(d, n, a, 16), rc = 0;
    int cnt = na > 0 ? na : 1;
    for (int i = 0; i < cnt && !rc; i++) {
        const ms_u8 *sd = na > 0 ? d + a[i].off : d;
        ms_u64 sn = na > 0 ? a[i].size : n;
        const char *nm = na > 0 ? ms_cpu_name(a[i].cputype, a[i].cpusub) : arch_name_of(d, n);
        if (arch && strcmp(arch, nm)) continue;
        ms_info in;
        if (ms_check_thin(sd, sn, &in) < 0) { fprintf(stderr, "%s: code object is not signed at all\n", arg); rc = 1; break; }
        if (!in.signed_ || !in.valid) {
            fprintf(stderr, "%s: %s\nIn architecture: %s\n", arg, in.why, nm);
            rc = 1;
        }
    }
    if (!rc && verbose) fprintf(stderr, "%s: valid on disk\n%s: satisfies its Designated Requirement\n", arg, arg);
    free(d);
    return rc;
}

static int do_sign(const char *arg, const ms_opts *base, int force, int remove) {
    char exe[PATH_MAX];
    int t = target_path(arg, exe, sizeof exe);
    if (t == -1) { fprintf(stderr, "%s: No such file or directory\n", arg); return 1; }
    if (t != 0) { fprintf(stderr, "%s: bundle format unrecognized, invalid, or unsuitable\n", arg); return 1; }
    ms_u64 n;
    ms_u8 *d = slurp(exe, &n);
    if (!d) { fprintf(stderr, "%s: %s\n", arg, strerror(errno)); return 1; }
    ms_arch a[16];
    int na = ms_fat(d, n, a, 16);
    ms_macho m;
    if (na < 0 || (na == 0 && ms_parse(d, n, &m))) {
        fprintf(stderr, "%s: %s\n", arg, remove ? "code object is not signed at all" : "bundle format unrecognized, invalid, or unsuitable");
        free(d);
        return 1;
    }
    /* já assinado? */
    int signed_ = 0;
    for (int i = 0; i < (na > 0 ? na : 1); i++) {
        ms_macho mm;
        if (!ms_parse(na > 0 ? d + a[i].off : d, na > 0 ? a[i].size : n, &mm) && mm.lc_sig) {
            /* a assinatura do linker (linker-signed) não conta como assinatura para o -f */
            ms_sb sb;
            const ms_u8 *sd = na > 0 ? d + a[i].off : d;
            ms_u64 sn = na > 0 ? a[i].size : n;
            const ms_blob *cd;
            if (!ms_superblob(sd, sn, &mm, &sb) && (cd = ms_find(&sb, 0)) && cd->n >= 16 && (ms_be32(cd->p + 12) & MS_CS_LINKER_SIGNED)) continue;
            signed_ = 1;
        }
    }
    if (!remove && signed_ && !force) { fprintf(stderr, "%s: is already signed\n", arg); free(d); return 1; }
    ms_opts o = *base;
    o.basename = base_name(exe);
    o.host_cpu = HOST_CPU;
    ms_out out = {0};
    char *ident = NULL;
    int r = ms_sign_file(d, n, &o, remove, &out, &ident);
    if (r == 1) { free(d); return 0; }   /* --remove-signature num arquivo sem assinatura: nada a fazer */
    if (r) { fprintf(stderr, "%s: %s\n", arg, ms_err); free(d); return 1; }
    if (!remove && signed_) fprintf(stderr, "%s: replacing existing signature\n", arg);
    if (replace_file(exe, out.d, out.n)) { fprintf(stderr, "%s: %s\n", arg, strerror(errno)); free(out.d); free(d); free(ident); return 1; }
    if (!remove && verbose) {
        char fmt[128]; const ms_u8 *sd; ms_u64 sn;
        pick_slice(out.d, out.n, NULL, &sd, &sn, fmt, sizeof fmt);
        fprintf(stderr, "%s: signed %s [%s]\n", arg, fmt, ident ? ident : "");
    }
    free(out.d); free(d); free(ident);
    return 0;
}

static void usage(void) {
    fprintf(stderr, "Usage: codesign -s identity [-fv*] [-o flags] [-r reqs] [-i ident] path ... # sign\n"
                    "       codesign -v [-v*] [-R=<req string>|-R <req file path>] path|[+]pid ... # verify\n"
                    "       codesign -d [options] path ... # display contents\n"
                    "       codesign -h pid ... # display hosting paths\n");
}

int main(int argc, char **argv) {
    const char *identity = NULL, *ents = NULL, *arch = NULL;
    int display = 0, verify = 0, force = 0, remove = 0, reqs = 0, xml = 0;
    ms_opts o;
    memset(&o, 0, sizeof o);
    char **files = calloc(argc + 1, sizeof *files);
    int nf = 0;
    for (int i = 1; i < argc; i++) {
        char *a = argv[i];
        if (a[0] != '-' || !a[1]) { files[nf++] = a; continue; }
        if (!strcmp(a, "--")) { while (++i < argc) files[nf++] = argv[i]; break; }
        if (a[1] == '-') {
            char *eq = strchr(a, '=');
            size_t kl = eq ? (size_t)(eq - a) : strlen(a);
            const char *val = eq ? eq + 1 : NULL;
#define LONG(s) (kl == strlen(s) && !strncmp(a, s, kl))
#define NEED() do { if (!val) { if (i + 1 >= argc) { usage(); return 2; } val = argv[++i]; } } while (0)
            if (LONG("--sign")) { NEED(); identity = val; }
            else if (LONG("--force")) force = 1;
            else if (LONG("--verbose")) verbose += val ? atoi(val) : 1;
            else if (LONG("--display")) display = 1;
            else if (LONG("--verify")) verify = 1;
            else if (LONG("--identifier")) { NEED(); o.identifier = strdup(val); }
            else if (LONG("--options")) { NEED(); if (parse_flags(val, &o.flags)) { fprintf(stderr, "%s: invalid option flag\n", val); return 2; } o.flags_set = 1; }
            else if (LONG("--entitlements")) { NEED(); ents = val; }
            else if (LONG("--preserve-metadata")) {
                const char *l = val ? val : "identifier,entitlements,requirements,flags,runtime";
                o.preserve_ident |= strstr(l, "identifier") != NULL;
                o.preserve_ent |= strstr(l, "entitlements") != NULL;
                o.preserve_reqs |= strstr(l, "requirements") != NULL;
                o.preserve_flags |= strstr(l, "flags") != NULL;
                o.preserve_runtime |= strstr(l, "runtime") != NULL;
            }
            else if (LONG("--remove-signature")) remove = 1;
            else if (LONG("--requirements")) { NEED(); reqs = 1; }
            else if (LONG("--architecture") || LONG("--arch")) { NEED(); arch = val; }
            else if (LONG("--xml")) xml = 1;
            else if (LONG("--timestamp") || LONG("--strict") || LONG("--deep") || LONG("--generate-entitlement-der") ||
                     LONG("--no-strict") || LONG("--all-architectures") || LONG("--continue") || LONG("--dryrun") || LONG("--der")) { /* aceito */ }
            else if (LONG("--keychain") || LONG("--prefix") || LONG("--file-list") || LONG("--team-identifier") || LONG("--bundle-version") || LONG("--test-requirement")) { NEED(); }
            else { fprintf(stderr, "codesign: unrecognized option `%s'\n", a); usage(); return 2; }
            continue;
        }
        for (char *c = a + 1; *c; c++) {
            const char *val = c[1] ? c + 1 : NULL;
            switch (*c) {
            case 'v': if (!display && !identity) verify = verify ? verify : 1; verbose++; continue;
            case 'd': display = 1; continue;
            case 'f': force = 1; continue;
            case 's': case 'i': case 'o': case 'r': case 'a': case 'R': case 'P': case 'D': case 'h': {
                char opt = *c;
                if (!val) { if (i + 1 >= argc) { usage(); return 2; } val = argv[++i]; }
                if (opt == 's') identity = val;
                else if (opt == 'i') o.identifier = strdup(val);
                else if (opt == 'o') { if (parse_flags(val, &o.flags)) { fprintf(stderr, "%s: invalid option flag\n", val); return 2; } o.flags_set = 1; }
                else if (opt == 'r') reqs = !strcmp(val, "-");
                else if (opt == 'a') arch = val;
                goto next;
            }
            default: fprintf(stderr, "codesign: invalid option -- %c\n", *c); usage(); return 2;
            }
        }
    next:;
    }
    if (!nf) { usage(); return 2; }
    int rc = 0;
    if (identity || remove) {
        if (identity && strcmp(identity, "-")) {
            /* o mOS não tem identidades de assinatura no Keychain */
            fprintf(stderr, "%s: no identity found\n", identity);
            return 1;
        }
        ms_u8 *entd = NULL; ms_u64 entn = 0;
        if (ents && !remove) {
            entd = slurp(ents, &entn);
            if (!entd) { fprintf(stderr, "%s: %s\n", ents, strerror(errno)); return 1; }
            o.ent = entd; o.entn = entn;
        }
        for (int i = 0; i < nf; i++) rc |= do_sign(files[i], &o, force, remove);
        free(entd);
        return rc;
    }
    if (display) {
        for (int i = 0; i < nf; i++) rc |= do_display(files[i], arch, reqs, ents, xml);
        return rc;
    }
    if (verify) {
        if (verbose) verbose--;   /* o primeiro -v é o verbo */
        for (int i = 0; i < nf; i++) rc |= do_verify(files[i], arch);
        return rc;
    }
    usage();
    return 2;
}
