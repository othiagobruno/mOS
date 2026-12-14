/* mOS — lsbom(8): lista um Bom (bom(5)) com a saída do /usr/bin/lsbom do macOS. Motor: userland/pkg/bom.c.
 *   lsbom [-b] [-c] [-d] [-f] [-l] [-m] [-s] [-x] [--arch arq] [-p parâmetros] bom ...
 * Os scripts de desinstalação leem os recibos assim ("lsbom -fls /var/db/receipts/<id>.bom"); o installer do mOS
 * grava o Bom do pacote no recibo. Teste de host: tools/bom_test.sh (oráculo: o lsbom do macOS nos recibos do
 * próprio sistema). */
#include <grp.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../pkg/bom.c"

static uint8_t *slurp(const char *p, uint64_t *n) {
    FILE *f = fopen(p, "rb");
    if (!f) return NULL;
    size_t cap = 1 << 16, len = 0;
    uint8_t *b = malloc(cap);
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

static void usage(void) {
    fprintf(stderr, "Usage: lsbom [-h] [-s] [-f] [-d] [-l] [-b] [-c] [-m] [-x]\n    [--arch archVal] [-p parameters] bom ...\n");
}

static void modestr(uint32_t m, char *o) {
    switch (m & 0170000) {
    case 0040000: o[0] = 'd'; break;
    case 0120000: o[0] = 'l'; break;
    case 0060000: o[0] = 'b'; break;
    case 0020000: o[0] = 'c'; break;
    case 0010000: o[0] = 'p'; break;
    case 0140000: o[0] = 's'; break;
    case 0100000: o[0] = '-'; break;
    default: o[0] = '?';
    }
    const char *rwx = "rwxrwxrwx";
    for (int i = 0; i < 9; i++) o[1 + i] = m & (0400 >> i) ? rwx[i] : '-';
    if (m & 04000) o[3] = m & 0100 ? 's' : 'S';
    if (m & 02000) o[6] = m & 0010 ? 's' : 'S';
    if (m & 01000) o[9] = m & 0001 ? 't' : 'T';
    o[10] = ' '; o[11] = 0;
}
static void timestr(uint32_t t, char *o, size_t cap) {
    time_t tt = (time_t)t;
    struct tm tm;
    localtime_r(&tt, &tm);
    strftime(o, cap, "%a %b %e %H:%M:%S %Y", &tm);
}
static const char *uname_of(uint32_t u, char *buf) {
    struct passwd *p = getpwuid((uid_t)u);
    if (p && p->pw_name) return p->pw_name;
    sprintf(buf, "%u", u);
    return buf;
}
static const char *gname_of(uint32_t g, char *buf) {
    struct group *p = getgrgid((gid_t)g);
    if (p && p->gr_name) return p->gr_name;
    sprintf(buf, "%u", g);
    return buf;
}
static int arch_cpu(const char *a, uint32_t *cpu) {
    static const struct { const char *n; uint32_t c; } A[] = {
        {"i386", 7}, {"x86_64", 0x01000007}, {"x86_64h", 0x01000007}, {"ppc", 18}, {"ppc64", 0x01000012},
        {"arm", 12}, {"arm64", 0x0100000c}, {"arm64e", 0x0100000c}};
    for (size_t i = 0; i < sizeof A / sizeof A[0]; i++) if (!strcmp(a, A[i].n)) { *cpu = A[i].c; return 0; }
    return -1;
}

int main(int argc, char **argv) {
    int fb = 0, fc = 0, fd = 0, ff = 0, fl = 0, mtimes = 0, simple = 0, nomode = 0;
    const char *params = NULL, *arch = NULL;
    char **files = calloc((size_t)argc + 1, sizeof *files);
    int nf = 0;
    for (int i = 1; i < argc; i++) {
        char *a = argv[i];
        if (!strcmp(a, "--arch")) { if (++i >= argc) { usage(); return 1; } arch = argv[i]; continue; }
        if (!strcmp(a, "-h") || !strcmp(a, "--help")) { usage(); return 0; }
        if (a[0] != '-' || !a[1]) { files[nf++] = a; continue; }
        for (char *c = a + 1; *c; c++) {
            switch (*c) {
            case 'b': fb = 1; break;
            case 'c': fc = 1; break;
            case 'd': fd = 1; break;
            case 'f': ff = 1; break;
            case 'l': fl = 1; break;
            case 'm': mtimes = 1; break;
            case 's': simple = 1; break;
            case 'x': nomode = 1; break;
            case 'p':
                if (c[1]) params = c + 1;
                else if (++i < argc) params = argv[i];
                else { usage(); return 1; }
                goto next;
            default: fprintf(stderr, "lsbom: invalid option -- %c\n", *c); usage(); return 1;
            }
        }
    next:;
    }
    if (params) {
        for (const char *p = params; *p; p++)
            if (!strchr("cfFgGmMsStTuU/l", *p)) { fprintf(stderr, "Unknown print option '%c'\n", *p); usage(); return 1; }
    }
    uint32_t want_cpu = 0;
    if (arch && arch_cpu(arch, &want_cpu)) { fprintf(stderr, "lsbom: unknown architecture %s\n", arch); return 1; }
    if (!nf) { usage(); return 1; }
    int any = fb || fc || fd || ff || fl;
    int rc = 0;
    for (int fi = 0; fi < nf; fi++) {
        uint64_t n;
        uint8_t *d = slurp(files[fi], &n);
        bom_list l;
        if (!d) { fprintf(stderr, "can't open %s: %s\n**** Can't open %s.\n", files[fi], "No such file or directory", files[fi]); rc = 1; continue; }
        if (bom_read(d, n, &l)) { fprintf(stderr, "%s is not a bom file\n", files[fi]); free(d); rc = 1; continue; }
        for (int i = 0; i < l.n; i++) {
            bom_ent *e = &l.e[i];
            int isdev = e->type == 4, isblk = isdev && (e->mode & 0170000) == 0060000;
            if (any) {
                int ok = (fd && e->type == 2) || (ff && e->type == 1) || (fl && e->type == 3) ||
                         (fb && isblk) || (fc && isdev && !isblk);
                if (!ok) continue;
            }
            uint32_t size = e->size, crc = e->crc;
            if (arch && e->type == 1 && e->narch) {
                int k;
                for (k = 0; k < e->narch && e->arch[k].cpu != want_cpu; k++) ;
                if (k == e->narch) continue;
                size = e->arch[k].size; crc = e->arch[k].crc;
            }
            if (simple || (e->simple && !params)) { printf("%s\n", e->path); continue; }
            char ub[16], gb[16], ms[12], ts[64];
            if (params) {
                for (const char *p = params; *p; p++) {
                    int dir = e->type == 2;
                    switch (*p) {
                    case 'c': if (!dir && !isdev) printf("%u", crc); break;
                    case 'f': printf("%s", e->path); break;
                    case 'F': printf("\"%s\"", e->path); break;
                    case 'g': printf("%u", e->gid); break;
                    case 'G': printf("%s", gname_of(e->gid, gb)); break;
                    case 'm': printf("%o", e->mode); break;
                    case 'M': modestr(e->mode, ms); printf("%s", ms); break;
                    case 's': if (!dir) printf("%u", size); break;
                    case 'S': if (!dir) printf("%u", size); break;
                    case 't': if (!dir) printf("%u", e->mtime); break;
                    case 'T': if (!dir) { timestr(e->mtime, ts, sizeof ts); printf("%s", ts); } break;
                    case 'u': printf("%u", e->uid); break;
                    case 'U': printf("%s", uname_of(e->uid, ub)); break;
                    case '/': printf("%u/%u", e->uid, e->gid); break;
                    case 'l': if (e->type == 3) printf("%s", e->link ? e->link : "(null)"); break;   /* "(null)": o que o macOS imprime */
                    }
                    if (p[1]) putchar('\t');
                }
                putchar('\n');
                continue;
            }
            printf("%s", e->path);
            if (!(nomode && (e->type == 2 || e->type == 3))) printf("\t%o", e->mode);
            printf("\t%u/%u", e->uid, e->gid);
            if (e->type == 1) {
                printf("\t%u\t%u", size, crc);
                if (mtimes) { timestr(e->mtime, ts, sizeof ts); printf("\t%s", ts); }
            } else if (e->type == 3) printf("\t%u\t%u\t%s", size, crc, e->link ? e->link : "");
            else if (isdev) printf("\t%u", crc);
            putchar('\n');
        }
        bom_list_free(&l);
        free(d);
    }
    return rc;
}
