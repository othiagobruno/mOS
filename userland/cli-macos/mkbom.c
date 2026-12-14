/* mOS — mkbom(8): cria um Bom (bom(5)) a partir de uma pasta ou de uma lista no formato do lsbom, como o
 * /usr/bin/mkbom do macOS. Motor: userland/pkg/bom.c.
 *   mkbom [-s] pasta bom          (-s: Bom só de caminhos)
 *   mkbom [-s] -i lista bom       (lista: "caminho\tmodo\tuid/gid[\ttamanho\tcrc[\talvo]]"; com -s, só caminhos)
 * O Homebrew copia um volume com "mkbom -s -i lista bom" e "ditto --bom bom origem destino". Teste de host:
 * tools/bom_test.sh (o lsbom do macOS lê o Bom do mOS e lista o mesmo que lista o do mkbom da Apple).
 * Não grava a lista de fatias de um Mach-O universal (lsbom --arch) nem links físicos. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../pkg/bom.c"

static void usage(void) {
    fprintf(stderr, "Usage: mkbom [-h] [-s] directory bom\n       mkbom [-s] -i filelist bom\n");
}

static int namecmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

static int file_crc(const char *p, uint32_t *crc) {
    int fd = open(p, O_RDONLY);
    if (fd < 0) return -1;
    bom_crc_t s = {0, 0};
    uint8_t buf[65536];
    ssize_t r;
    while ((r = read(fd, buf, sizeof buf)) > 0) bom_crc_add(&s, buf, (size_t)r);
    close(fd);
    *crc = bom_crc_end(&s);
    return r < 0 ? -1 : 0;
}

static int add_path(bom_list *l, const char *real, const char *rel, int simple, int depth) {
    struct stat st;
    if (lstat(real, &st)) { fprintf(stderr, "mkbom: %s: %s\n", real, strerror(errno)); return -1; }
    bom_ent e = {0};
    e.path = strdup(rel);
    e.mode = st.st_mode & 0xffff; e.uid = st.st_uid; e.gid = st.st_gid; e.mtime = (uint32_t)st.st_mtime;
    switch (st.st_mode & S_IFMT) {
    case S_IFDIR: e.type = 2; e.size = (uint32_t)st.st_size; break;
    case S_IFLNK: {
        e.type = 3;
        char t[4096];
        ssize_t n = readlink(real, t, sizeof t - 1);
        if (n < 0) n = 0;
        t[n] = 0;
        e.link = strdup(t);
        e.size = (uint32_t)n;
        e.crc = bom_cksum((uint8_t *)t, (size_t)n);
        break;
    }
    case S_IFBLK: case S_IFCHR: e.type = 4; e.crc = (uint32_t)st.st_rdev; break;
    case S_IFREG:
        e.type = 1; e.size = (uint32_t)st.st_size;
        if (!simple && file_crc(real, &e.crc)) { fprintf(stderr, "mkbom: %s: %s\n", real, strerror(errno)); free(e.path); return -1; }
        break;
    default: free(e.path); return 0;   /* fifo e socket ficam de fora */
    }
    bom_list_add(l, e);
    if (e.type != 2 || depth > 512) return 0;
    DIR *d = opendir(real);
    if (!d) return 0;
    char **names = NULL; int nn = 0, cap = 0;
    struct dirent *de;
    while ((de = readdir(d))) {
        if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, "..")) continue;
        if (nn == cap) { cap = cap ? cap * 2 : 32; names = realloc(names, sizeof *names * (size_t)cap); }
        names[nn++] = strdup(de->d_name);
    }
    closedir(d);
    qsort(names, (size_t)nn, sizeof *names, namecmp);
    int rc = 0;
    for (int i = 0; i < nn; i++) {
        size_t a = strlen(real) + strlen(names[i]) + 2, b = strlen(rel) + strlen(names[i]) + 2;
        char *r2 = malloc(a), *p2 = malloc(b);
        snprintf(r2, a, "%s/%s", real, names[i]);
        snprintf(p2, b, "%s/%s", rel, names[i]);
        if (add_path(l, r2, p2, simple, depth + 1)) rc = -1;
        free(r2); free(p2); free(names[i]);
    }
    free(names);
    return rc;
}

static int has_path(const bom_list *l, const char *p, size_t n) {
    for (int i = l->n - 1; i >= 0; i--) if (strlen(l->e[i].path) == n && !memcmp(l->e[i].path, p, n)) return i;
    return -1;
}

static int from_list(bom_list *l, FILE *f, int simple) {
    char line[8192];
    while (fgets(line, sizeof line, f)) {
        size_t n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        if (!n) continue;
        char *fld[8]; int nf = 0;
        for (char *s = line;;) {
            if (nf < 8) fld[nf++] = s;
            char *t = strchr(s, '\t');
            if (!t) break;
            *t = 0; s = t + 1;
        }
        bom_ent e = {0};
        if (!simple) {
            if (nf < 3) { fprintf(stderr, "mkbom: Not enough fields\nmkbom: Can't insert (null)\n"); continue; }
            e.mode = (uint32_t)strtoul(fld[1], NULL, 8);
            char *sl = strchr(fld[2], '/');
            e.uid = (uint32_t)strtoul(fld[2], NULL, 10); e.gid = sl ? (uint32_t)strtoul(sl + 1, NULL, 10) : 0;
            switch (e.mode & 0170000) {
            case 0040000: e.type = 2; break;
            case 0120000: e.type = 3; break;
            case 0060000: case 0020000: e.type = 4; break;
            default: e.type = 1;
            }
            int need = e.type == 1 ? 5 : e.type == 3 ? 6 : e.type == 4 ? 4 : 3;
            if (nf < need) { fprintf(stderr, "mkbom: Improperly formatted field\nmkbom: Can't insert (null)\n"); continue; }
            if (e.type == 1 || e.type == 3) { e.size = (uint32_t)strtoul(fld[3], NULL, 10); e.crc = (uint32_t)strtoul(fld[4], NULL, 10); }
            if (e.type == 3) e.link = strdup(fld[5]);
            if (e.type == 4) e.crc = (uint32_t)strtoul(fld[3], NULL, 10);
        } else e.type = 1;
        const char *slash = strrchr(fld[0], '/');
        if (slash) {
            size_t pl = (size_t)(slash - fld[0]);
            int pi = has_path(l, fld[0], pl);
            if (pi < 0) {
                fprintf(stderr, "mkbom: Parent %.*s not present in bom\nparent directory %.*s does not exist\nmkbom: Can't insert %s\n",
                        (int)pl, fld[0], (int)pl, fld[0], fld[0]);
                free(e.link);
                continue;
            }
            if (simple) l->e[pi].type = 2;   /* só de caminhos: quem tem filho é pasta */
        } else if (strcmp(fld[0], ".")) {
            fprintf(stderr, "mkbom: Can't insert %s\n", fld[0]);
            free(e.link);
            continue;
        }
        e.path = strdup(fld[0]);
        bom_list_add(l, e);
    }
    return 0;
}

int main(int argc, char **argv) {
    int simple = 0;
    const char *list = NULL;
    char *pos[4]; int np = 0;
    for (int i = 1; i < argc; i++) {
        char *a = argv[i];
        if (!strcmp(a, "-h") || !strcmp(a, "--help")) { usage(); return 0; }
        if (!strcmp(a, "-s")) { simple = 1; continue; }
        if (!strcmp(a, "-i")) { if (++i >= argc) { usage(); return 1; } list = argv[i]; continue; }
        if (a[0] == '-' && a[1]) { fprintf(stderr, "mkbom: invalid option -- %c\n", a[1]); usage(); return 1; }
        if (np < 4) pos[np++] = a;
    }
    if ((list && np != 1) || (!list && np != 2)) { usage(); return 1; }
    const char *out = pos[np - 1];
    bom_list l = {0};
    if (list) {
        FILE *f = strcmp(list, "-") ? fopen(list, "r") : stdin;
        if (!f) { fprintf(stderr, "mkbom: can't open %s: %s\n", list, strerror(errno)); return 1; }
        from_list(&l, f, simple);
        if (f != stdin) fclose(f);
    } else {
        struct stat st;
        if (stat(pos[0], &st) || !S_ISDIR(st.st_mode)) { fprintf(stderr, "mkbom: %s is not a directory\n", pos[0]); return 1; }
        if (add_path(&l, pos[0], ".", simple, 0)) { bom_list_free(&l); return 1; }
    }
    uint8_t *d; uint64_t n;
    if (bom_write(&l, simple, &d, &n)) { fprintf(stderr, "mkbom: can't write %s\n", out); bom_list_free(&l); return 1; }
    FILE *f = fopen(out, "wb");
    if (!f || fwrite(d, 1, n, f) != n || fclose(f)) { fprintf(stderr, "can't open %s: %s\n**** Can't open %s.\n", out, strerror(errno), out); return 1; }
    free(d);
    bom_list_free(&l);
    return 0;
}
