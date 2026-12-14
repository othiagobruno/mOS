/* mmapcmp: o conteúdo de um arquivo grande lido por mmap é o mesmo do read/pread?
 * Para cada arquivo: FNV-1a de 64 bits do read inteiro, do mmap inteiro (MAP_PRIVATE e MAP_SHARED) e de janelas
 * de mmap com deslocamento (múltiplos de 16 KiB e de 4 KiB, que no arm64 devem dar EINVAL), comparadas com o pread
 * do mesmo trecho. Saída "mmapcmp: N/N ok" no stdout (serial do mOS). Montagem: monta.sh. */
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

static int ok, total;
static uint64_t fnv(const unsigned char *p, size_t n) {
    uint64_t h = 1469598103934665603ull;
    for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 1099511628211ull; }
    return h;
}
static void conf(const char *o, int bom) { total++; if (bom) ok++; else printf("mmapcmp: FALHA %s\n", o); }

static void um(const char *path) {
    int fd = open(path, O_RDONLY);
    if (fd < 0) { printf("mmapcmp: %s: open errno %d\n", path, errno); conf(path, 0); return; }
    struct stat st; fstat(fd, &st);
    size_t n = (size_t)st.st_size;
    unsigned char *b = malloc(n);
    size_t got = 0;
    while (got < n) { ssize_t r = read(fd, b + got, n - got > (1u << 20) ? (1u << 20) : n - got); if (r <= 0) break; got += (size_t)r; }
    char o[256];
    snprintf(o, sizeof o, "%s read %zu de %zu", path, got, n); conf(o, got == n);
    uint64_t hr = fnv(b, n);
    for (int sh = 0; sh < 2; sh++) {
        unsigned char *m = mmap(NULL, n, PROT_READ, sh ? MAP_SHARED : MAP_PRIVATE, fd, 0);
        snprintf(o, sizeof o, "%s mmap %s", path, sh ? "shared" : "private");
        if (m == MAP_FAILED) { printf("mmapcmp: %s errno %d\n", o, errno); conf(o, 0); continue; }
        uint64_t hm = fnv(m, n);
        if (hm != hr) {     /* onde difere: primeiro e último byte */
            size_t a = 0, z = n; while (a < n && m[a] == b[a]) a++; while (z > a && m[z - 1] == b[z - 1]) z--;
            printf("mmapcmp: %s difere em [%#zx, %#zx) de %#zx\n", o, a, z, n);
        }
        conf(o, hm == hr);
        munmap(m, n);
    }
    /* janelas com deslocamento: 16 KiB * k e um pedaço que cruza o fim */
    size_t offs[] = { 0x4000, 0x8000, 0x10000, 0x104000, n > 0x300000 ? 0x2f4000 : 0x4000, (n & ~(size_t)0x3fff) - 0x4000 };
    for (unsigned i = 0; i < sizeof offs / sizeof *offs; i++) {
        size_t off = offs[i], len = n - off < 0x23456 ? n - off : 0x23456;
        unsigned char *m = mmap(NULL, len, PROT_READ, MAP_PRIVATE, fd, (off_t)off);
        snprintf(o, sizeof o, "%s janela %#zx+%#zx", path, off, len);
        if (m == MAP_FAILED) { printf("mmapcmp: %s errno %d\n", o, errno); conf(o, 0); continue; }
        unsigned char *p = malloc(len);
        ssize_t r = pread(fd, p, len, (off_t)off);
        int igual = r == (ssize_t)len && !memcmp(m, p, len) && !memcmp(m, b + off, len);
        if (!igual) printf("mmapcmp: %s pread %zd\n", o, r);
        conf(o, igual);
        free(p); munmap(m, len);
    }
    /* deslocamento de 4 KiB fora de 16 KiB: o macOS arm64 recusa com EINVAL */
    if (sizeof(void *) == 8 && getpagesize() == 0x4000) {
        void *m = mmap(NULL, 0x1000, PROT_READ, MAP_PRIVATE, fd, 0x1000);
        snprintf(o, sizeof o, "%s mmap em 0x1000 recusado (pagina 16 KiB)", path);
        conf(o, m == MAP_FAILED && errno == EINVAL);
        if (m != MAP_FAILED) munmap(m, 0x1000);
    }
    printf("mmapcmp: %s %zu bytes fnv %016llx\n", path, n, (unsigned long long)hr);
    free(b); close(fd);
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    printf("mmapcmp: pagina %d\n", getpagesize());
    if (argc > 1) for (int i = 1; i < argc; i++) um(argv[i]);
    else { um("/usr/lib/libicucore.A.dylib"); um("/usr/lib/swift/libswiftFoundation.dylib"); }
    printf("mmapcmp: %d/%d ok\n", ok, total);
    return ok == total ? 0 : 1;
}
